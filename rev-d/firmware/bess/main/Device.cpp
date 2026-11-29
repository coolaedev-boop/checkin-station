// Telemetry, battery/backlight and haptics on the P4 board.
#include "Config.h"
#include "Device.h"
#include "Network.h"
#include "Prefs.h"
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
#include <atomic>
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
//  Power: battery voltage on BAT_ADC (GPIO20) through the board's divider
// ============================================================================
namespace {
constexpr int BAT_GPIO = 20;
adc_oneshot_unit_handle_t g_adc = nullptr;
adc_channel_t             g_chan;
adc_cali_handle_t         g_cali = nullptr;
std::atomic<int>          g_percent{-1};
uint32_t                  g_lastReadMs = 0;
float                     g_filtered = 0;

// Resting Li-ion voltage -> charge, 3.0 V empty, 4.2 V full
int percentFor(float v) {
  static const float V[] = {3.00f, 3.45f, 3.68f, 3.74f, 3.77f, 3.79f, 3.82f, 3.87f, 3.92f, 3.98f, 4.06f, 4.20f};
  static const int   P[] = {0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
  if (v <= V[0]) return 0;
  for (int i = 1; i < 12; ++i)
    if (v < V[i]) return P[i - 1] + int((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
  return 100;
}

void sample() {
  if (!g_adc) return;
  int sum = 0, n = 0;
  for (int i = 0; i < 16; ++i) {
    int raw = 0, mv = 0;
    if (adc_oneshot_read(g_adc, g_chan, &raw) != ESP_OK) continue;
    if (g_cali && adc_cali_raw_to_voltage(g_cali, raw, &mv) == ESP_OK) sum += mv;
    else sum += raw * 3300 / 4095;
    ++n;
  }
  if (!n) return;
  const float volts = sum / float(n) / 1000.f * BATTERY_DIVIDER;
  if (volts < 2.5f) {                          // nothing on the battery socket (USB power only)
    g_percent = -1;
    g_filtered = 0;
    return;
  }
  g_filtered = g_filtered == 0 ? volts : g_filtered * 0.8f + volts * 0.2f;   // smooth out load dips
  g_percent = percentFor(g_filtered);
}
}  // namespace

void Power::begin() {
  adc_unit_t unit;
  if (adc_oneshot_io_to_channel(BAT_GPIO, &unit, &g_chan) != ESP_OK) return;
  adc_oneshot_unit_init_cfg_t ucfg{};
  ucfg.unit_id = unit;
  if (adc_oneshot_new_unit(&ucfg, &g_adc) != ESP_OK) return;
  adc_oneshot_chan_cfg_t ccfg{};
  ccfg.atten    = ADC_ATTEN_DB_12;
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
  sample();
}

int Power::batteryPercent() {                  // UI calls this once a second; sample every 5 s
  const uint32_t now = static_cast<uint32_t>(esp_timer_get_time() / 1000);
  if (now - g_lastReadMs >= 5000) {
    g_lastReadMs = now;
    sample();
  }
  return g_percent.load();
}

void Power::setBacklight(int percent) { bsp_display_brightness_set(percent); }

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
  if (g_queue) xQueueSend(g_queue, &e, 0);     // never blocks the UI
}
