// Telemetry, battery/backlight and haptics on the P4 board.
#include "Config.h"
#include "Device.h"
#include "Network.h"
#include "Prefs.h"
#include "Platform.h"
#include "Rotation.h"
#include "bsp/esp-bsp.h"
#include "driver/i2c_master.h"
#include "driver/temperature_sensor.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "soc/soc_caps.h"
#include <math.h>
#include <stdio.h>

// ============================================================================
//  Telemetry
// ============================================================================
namespace {
char                         g_deviceId[13] = "000000000000";
temperature_sensor_handle_t  g_temp = nullptr;

const char* resetReasonStr(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON:   return "power_on";
    case ESP_RST_SW:        return "software";
    case ESP_RST_PANIC:     return "panic";
    case ESP_RST_INT_WDT:   return "int_wdt";
    case ESP_RST_TASK_WDT:  return "task_wdt";
    case ESP_RST_WDT:       return "wdt";
    case ESP_RST_BROWNOUT:  return "brownout";
    case ESP_RST_DEEPSLEEP: return "deep_sleep";
    case ESP_RST_EXT:       return "external";
    default:                return "other";
  }
}
}  // namespace

void Telemetry::begin() {
  uint8_t mac[6] = {};
  esp_efuse_mac_get_default(mac);
  snprintf(g_deviceId, sizeof(g_deviceId), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  temperature_sensor_config_t cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(10, 80);
  if (temperature_sensor_install(&cfg, &g_temp) == ESP_OK) temperature_sensor_enable(g_temp);
  else g_temp = nullptr;
}

const char* Telemetry::deviceId() { return g_deviceId; }

SystemMetrics Telemetry::read() {
  SystemMetrics m{};
  m.uptimeSec    = static_cast<uint32_t>(esp_timer_get_time() / 1000000LL);
  m.heapFree     = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  m.heapMin      = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
  m.heapMaxAlloc = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
  m.heapTotal    = heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
  m.psramFree    = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  m.psramTotal   = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  float t = 0;
  if (g_temp && temperature_sensor_get_celsius(g_temp, &t) == ESP_OK) m.chipTempC = t;
  const NetworkStatus n = Network::status();
  m.wifiRssi    = n.state == NetworkState::Connected ? n.rssi : 0;
  m.cpuMhz      = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
  m.resetReason = resetReasonStr(esp_reset_reason());
  return m;
}

// ============================================================================
//  PowerHw: battery voltage on BAT_ADC (GPIO20) through the board's divider
//  (R12 200K over R15 100K, see Config.h), sampled every 2 s on a small task.
//  Everything made from those samples is in core/Power.cpp and core/Battery.cpp.
// ============================================================================
namespace {
constexpr int             BAT_GPIO = 20;
adc_oneshot_unit_handle_t g_adc = nullptr;
adc_channel_t             g_chan;
adc_cali_handle_t         g_cali = nullptr;
void (*g_poll)() = nullptr;

void powerTask(void*) {
  for (;;) {
    g_poll();
    vTaskDelay(pdMS_TO_TICKS(PowerHw::POLL_MS));
  }
}
}  // namespace

// The ADC is set up on first use: main.cpp reads the battery at power-on, before the rest
static void initAdc() {
  static bool tried = false;
  if (tried) return;
  tried = true;
  adc_unit_t unit;
  if (adc_oneshot_io_to_channel(BAT_GPIO, &unit, &g_chan) != ESP_OK) return;
  adc_oneshot_unit_init_cfg_t ucfg{};
  ucfg.unit_id = unit;
  if (adc_oneshot_new_unit(&ucfg, &g_adc) != ESP_OK) {
    g_adc = nullptr;
    return;
  }
  adc_oneshot_chan_cfg_t ccfg{};
  ccfg.atten    = ADC_ATTEN_DB_12;               // up to ~3.1 V at the pin; a full cell gives 1.4 V
  ccfg.bitwidth = ADC_BITWIDTH_DEFAULT;
  adc_oneshot_config_channel(g_adc, g_chan, &ccfg);
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
  adc_cali_curve_fitting_config_t cal{};
  cal.unit_id  = unit;
  cal.chan     = g_chan;
  cal.atten    = ADC_ATTEN_DB_12;
  cal.bitwidth = ADC_BITWIDTH_DEFAULT;
  if (adc_cali_create_scheme_curve_fitting(&cal, &g_cali) != ESP_OK) g_cali = nullptr;
#endif
}

void PowerHw::begin(void (*poll)()) {
  g_poll = poll;
  initAdc();
  if (!g_adc) ESP_LOGW("power", "battery ADC unavailable");
  else {
    const float v = cellVolts();
    ESP_LOGI("power", "battery %.3f V at boot (pin %.3f V, %s)", v, v / BATTERY_DIVIDER, g_cali ? "calibrated" : "raw");
  }
  poll();                                        // a first reading before the screens ask
  xTaskCreatePinnedToCore(powerTask, "power", 4096, nullptr, 1, nullptr, 0);
}

float PowerHw::cellVolts() {
  initAdc();
  if (!g_adc) return -1.f;
  int sum = 0, n = 0;
  for (int i = 0; i < 16; ++i) {
    int raw = 0, mv = 0;
    if (adc_oneshot_read(g_adc, g_chan, &raw) != ESP_OK) continue;
    if (g_cali && adc_cali_raw_to_voltage(g_cali, raw, &mv) == ESP_OK) sum += mv;
    else sum += raw * 3300 / 4095;
    ++n;
  }
  if (!n) return -1.f;
  return sum / float(n) / 1000.f * BATTERY_DIVIDER;
}

void PowerHw::setBacklight(int percent) { bsp_display_brightness_set(percent); }

// ============================================================================
//  Haptics: DRV2605L (I2C 0x5A on the BSP bus) driving a 180 Hz X-axis LRA
//  Closed loop with auto-resonance, overdrive and braking: crisp starts and stops.
//  Calibrated once on first boot; the results live in NVS.
// ============================================================================
namespace {
constexpr char     HTAG[] = "haptics";
constexpr uint8_t  ADDR = 0x5A;
constexpr uint8_t  REG_STATUS = 0x00, REG_MODE = 0x01, REG_LIBRARY = 0x03, REG_SEQ = 0x04, REG_GO = 0x0C;
constexpr uint8_t  REG_RATED = 0x16, REG_CLAMP = 0x17, REG_COMP = 0x18, REG_BEMF = 0x19, REG_FEEDBACK = 0x1A;
constexpr uint8_t  REG_CTRL1 = 0x1B, REG_CTRL2 = 0x1C, REG_CTRL3 = 0x1D, REG_CTRL4 = 0x1E;
// 2.0 Vrms rated, ~2.6 V overdrive, 180 Hz (datasheet formulas, 300 us sample time)
constexpr uint8_t  RATED_VOLTAGE = 0x72, OD_CLAMP = 0x84, DRIVE_TIME = 0x17;
constexpr uint8_t  FEEDBACK_LRA = 0xB6;        // LRA, 3x brake, medium loop gain, BEMF gain 2

i2c_master_dev_handle_t g_dev = nullptr;
QueueHandle_t           g_queue = nullptr;

bool wr(uint8_t reg, uint8_t v) {
  const uint8_t b[2] = {reg, v};
  return i2c_master_transmit(g_dev, b, 2, 20) == ESP_OK;
}
uint8_t rd(uint8_t reg) {
  uint8_t v = 0;
  i2c_master_transmit_receive(g_dev, &reg, 1, &v, 1, 20);
  return v;
}

bool calibrate(Prefs& prefs) {
  wr(REG_MODE, 0x07);                          // auto-calibration
  wr(REG_GO, 1);
  for (int i = 0; i < 40 && (rd(REG_GO) & 1); ++i) vTaskDelay(pdMS_TO_TICKS(50));
  if (rd(REG_STATUS) & 0x08) {
    ESP_LOGW(HTAG, "calibration failed: is the LRA connected?");
    return false;
  }
  prefs.putU8("comp", rd(REG_COMP));
  prefs.putU8("bemf", rd(REG_BEMF));
  prefs.putU8("fb", rd(REG_FEEDBACK));
  ESP_LOGI(HTAG, "calibrated");
  return true;
}

// Library 6 (LRA) effect numbers, plus waits (0x80 | n*10 ms)
struct Pattern { uint8_t seq[4]; };
Pattern patternFor(Haptics::Effect e) {
  switch (e) {
    case Haptics::Effect::Tap:       return {{4, 0, 0, 0}};        // sharp click
    case Haptics::Effect::Tick:      return {{24, 0, 0, 0}};       // sharp tick
    case Haptics::Effect::ToggleOn:  return {{1, 0, 0, 0}};        // strong click
    case Haptics::Effect::ToggleOff: return {{7, 0, 0, 0}};        // soft bump
    case Haptics::Effect::Success:   return {{24, 0x86, 1, 0}};    // tick, 60 ms, click
    case Haptics::Effect::Error:     return {{12, 0, 0, 0}};       // triple click
    case Haptics::Effect::PowerOn:   return {{82, 1, 0, 0}};       // ramp up, click
    case Haptics::Effect::Sleep:     return {{71, 0, 0, 0}};       // ramp down
  }
  return {{4, 0, 0, 0}};
}

void hapticTask(void*) {
  Haptics::Effect e;
  for (;;) {
    if (xQueueReceive(g_queue, &e, portMAX_DELAY) != pdTRUE) continue;
    Haptics::Effect next;
    while (xQueueReceive(g_queue, &next, 0) == pdTRUE) e = next;   // a burst: play only the latest
    const Pattern p = patternFor(e);
    wr(REG_GO, 0);
    for (int i = 0; i < 4; ++i) wr(REG_SEQ + i, p.seq[i]);
    wr(REG_SEQ + 4, 0);                        // end of sequence
    wr(REG_GO, 1);
  }
}
}  // namespace

void Haptics::begin() {
  if (!USE_HAPTICS) {
    ESP_LOGI(HTAG, "haptics turned off in Config.h");
    return;
  }
  if (bsp_i2c_init() != ESP_OK) return;
  i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
  if (!bus || i2c_master_probe(bus, ADDR, 50) != ESP_OK) {
    ESP_LOGI(HTAG, "no DRV2605L at 0x5A: haptics off");
    return;
  }
  i2c_device_config_t dc{};
  dc.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  dc.device_address  = ADDR;
  dc.scl_speed_hz    = 400000;
  if (i2c_master_bus_add_device(bus, &dc, &g_dev) != ESP_OK) return;

  wr(REG_MODE, 0x00);                          // out of standby, internal trigger
  wr(REG_RATED, RATED_VOLTAGE);
  wr(REG_CLAMP, OD_CLAMP);
  wr(REG_CTRL1, 0x80 | DRIVE_TIME);            // startup boost + drive time
  wr(REG_CTRL2, 0xF5);                         // bidirectional, default brake stabilizer/sample time
  wr(REG_CTRL3, 0x80);                         // closed loop (LRA_OPEN_LOOP = 0)
  wr(REG_CTRL4, 0x20);                         // auto-cal time 500 ms

  Prefs prefs;
  prefs.begin("haptics");
  if (prefs.getU8("fb")) {                     // calibrated before
    wr(REG_FEEDBACK, prefs.getU8("fb", FEEDBACK_LRA));
    wr(REG_COMP, prefs.getU8("comp"));
    wr(REG_BEMF, prefs.getU8("bemf"));
  } else {
    wr(REG_FEEDBACK, FEEDBACK_LRA);
    calibrate(prefs);
  }
  wr(REG_MODE, 0x00);
  wr(REG_LIBRARY, 6);                          // LRA library
  g_queue = xQueueCreate(8, sizeof(Haptics::Effect));
  xTaskCreatePinnedToCore(hapticTask, "haptics", 3072, nullptr, 6, nullptr, 0);
}

bool Haptics::present() { return g_queue != nullptr; }

void Haptics::play(Effect e) {
  // Low Power Mode keeps only the haptics that tell you something
  if (Power::lowPower() && (e == Effect::Tap || e == Effect::Tick || e == Effect::ToggleOn || e == Effect::ToggleOff)) return;
  if (g_queue) xQueueSend(g_queue, &e, 0);     // never blocks the UI
}

// ============================================================================
//  Motion: accelerometer for auto-rotate (see Device.h). Only gravity is used, at a
//  low rate with the sensor's own low-pass filter on, so it costs next to nothing.
// ============================================================================
namespace {
constexpr char MTAG[] = "motion";
enum class Imu : uint8_t { None, Mpu, Lsm, Qmi };
Imu                     g_imu = Imu::None;
const char*             g_imuName = "none";
i2c_master_dev_handle_t g_imuDev = nullptr;

bool imuWrite(uint8_t reg, uint8_t v) {
  const uint8_t b[2] = {reg, v};
  return i2c_master_transmit(g_imuDev, b, 2, 20) == ESP_OK;
}
bool imuRead(uint8_t reg, uint8_t* out, size_t n) { return i2c_master_transmit_receive(g_imuDev, &reg, 1, out, n, 20) == ESP_OK; }

bool attach(i2c_master_bus_handle_t bus, uint8_t addr) {
  if (i2c_master_probe(bus, addr, 30) != ESP_OK) return false;
  i2c_device_config_t dc{};
  dc.dev_addr_length = I2C_ADDR_BIT_LEN_7;
  dc.device_address  = addr;
  dc.scl_speed_hz    = 400000;
  return i2c_master_bus_add_device(bus, &dc, &g_imuDev) == ESP_OK;
}

void detach() {
  if (g_imuDev) i2c_master_bus_rm_device(g_imuDev);
  g_imuDev = nullptr;
}

bool identify(i2c_master_bus_handle_t bus) {
  uint8_t id = 0;
  for (uint8_t addr : {uint8_t(0x68), uint8_t(0x69)}) {           // MPU-6050/6500/9250, ICM-206xx
    if (!attach(bus, addr)) continue;
    if (imuRead(0x75, &id, 1) && (id == 0x68 || id == 0x70 || id == 0x71 || id == 0x72 || id == 0x73 || id == 0x98 ||
                                  id == 0x12 || id == 0xAF)) {
      imuWrite(0x6B, 0x00);                                        // wake
      imuWrite(0x1A, 0x05);                                        // low-pass ~10 Hz
      imuWrite(0x1C, 0x00);                                        // +-2 g
      g_imu = Imu::Mpu;
      g_imuName = id == 0x68 ? "MPU-6050" : id == 0x70 ? "MPU-6500" : "MPU/ICM";
      return true;
    }
    detach();
  }
  for (uint8_t addr : {uint8_t(0x6A), uint8_t(0x6B)}) {           // LSM6DS3/DSL/DSO/DSR, QMI8658
    if (!attach(bus, addr)) continue;
    if (imuRead(0x0F, &id, 1) && id >= 0x69 && id <= 0x6C) {
      imuWrite(0x12, 0x44);                                        // CTRL3_C: block data update, address auto-increment
      imuWrite(0x10, 0x20);                                        // CTRL1_XL: 26 Hz, +-2 g
      g_imu = Imu::Lsm;
      g_imuName = id == 0x6C ? "LSM6DSO" : "LSM6DS3";
      return true;
    }
    if (imuRead(0x00, &id, 1) && id == 0x05) {
      imuWrite(0x02, 0x40);                                        // CTRL1: address auto-increment, little endian
      imuWrite(0x03, 0x06);                                        // CTRL2: +-2 g
      imuWrite(0x08, 0x01);                                        // CTRL7: accelerometer on
      g_imu = Imu::Qmi;
      g_imuName = "QMI8658";
      return true;
    }
    detach();
  }
  return false;
}

bool readAccel(float a[3]) {                     // sensor axes, any scale
  uint8_t b[6];
  switch (g_imu) {
    case Imu::Mpu:
      if (!imuRead(0x3B, b, 6)) return false;
      for (int i = 0; i < 3; ++i) a[i] = int16_t(uint16_t(b[2 * i] << 8 | b[2 * i + 1]));
      return true;
    case Imu::Lsm:
    case Imu::Qmi:
      if (!imuRead(g_imu == Imu::Lsm ? 0x28 : 0x35, b, 6)) return false;
      for (int i = 0; i < 3; ++i) a[i] = int16_t(uint16_t(b[2 * i + 1] << 8 | b[2 * i]));
      return true;
    default: return false;
  }
}

float panelAxis(const float a[3], int8_t which) { return which > 0 ? a[which - 1] : -a[-which - 1]; }

void motionTask(void*) {
  uint32_t lastLog = 0;
  for (;;) {
    float a[3];
    if (readAccel(a)) {
      // At rest an accelerometer reads +1 g pointing up: "down" is the opposite
      const float x = -panelAxis(a, IMU_PANEL_X), y = -panelAxis(a, IMU_PANEL_Y), z = -panelAxis(a, IMU_PANEL_Z);
      const uint32_t now = Platform::millis();
      Rotation::onDown(x, y, z, now);
      if (now - lastLog >= 10000) {                                // for checking IMU_PANEL_* after fitting
        lastLog = now;
        const float g = sqrtf(x * x + y * y + z * z);
        if (g > 0) ESP_LOGI(MTAG, "down x %.2f y %.2f z %.2f -> %s", x / g, y / g, z / g, Rotation::name(Rotation::wanted()));
      }
    }
    vTaskDelay(pdMS_TO_TICKS(Power::lowPower() ? MOTION_POLL_LOW_POWER_MS : MOTION_POLL_MS));
  }
}
}  // namespace

void Motion::begin() {
  if (!USE_MOTION_SENSOR) {
    ESP_LOGI(MTAG, "motion sensor turned off in Config.h: Settings picks the orientation");
    return;
  }
  if (bsp_i2c_init() != ESP_OK) return;
  i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
  if (!bus || !identify(bus)) {
    ESP_LOGI(MTAG, "no motion sensor: Auto keeps the last orientation");
    return;
  }
  ESP_LOGI(MTAG, "%s found: the screen follows the device", g_imuName);
  Rotation::setSensorPresent(true);
  xTaskCreatePinnedToCore(motionTask, "motion", 3072, nullptr, 2, nullptr, 0);
}

bool        Motion::present() { return g_imu != Imu::None; }
const char* Motion::chip() { return g_imuName; }
