// ============================================================================
//  AVTF B.E.S.T. v2026.2 on the ESP32-P4 (Waveshare ESP32-P4-WIFI6-Touch-LCD-5).
//
//  Core 1: LVGL (the BSP's adapter task) runs the whole UI; the panel is rotated to
//          1280x720 landscape by the PPA, not the CPU.
//  Core 0: boot, then Bluetooth (scanner), Wi-Fi and the Apps Script tasks.
//  The app itself (app/core, app/ui) is shared with the Mac simulator.
// ============================================================================
#include "Battery.h"
#include "Boot.h"
#include "Screens.h"
#include "Display.h"
#include "Platform.h"
#include "Ui.h"
#include "bsp/esp-bsp.h"
#include "esp_lv_adapter.h"
#include "esp_heap_caps.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <algorithm>
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>
#include "zlib.h"

namespace {
constexpr char TAG[] = "bess";

void mountStorage() {
  // Item photos and the Sheets cache. Format only this app's own flash partition, and only
  // if it has never held a filesystem; the microSD card is never touched.
  esp_vfs_littlefs_conf_t conf{};
  conf.base_path              = "/data";
  conf.partition_label        = "storage";
  conf.format_if_mount_failed = true;
  conf.dont_mount             = false;
  const esp_err_t err = esp_vfs_littlefs_register(&conf);
  if (err != ESP_OK) ESP_LOGE(TAG, "storage: %s", esp_err_to_name(err));
  mkdir("/data/items", 0775);
}

void bootTask(void*) {
  Boot::run();
  vTaskDelete(nullptr);
}
// ---- Turning the screen -------------------------------------------------------------
// The adapter draws the UI turned by the PPA (patched for runtime changes: see
// components/esp_lvgl_adapter/PATCHED.md). It doesn't turn touch, so the GT911 runs with no
// swap/mirror (it reports panel coordinates, 720 x 1280) and this maps them per angle:
// the inverse of the adapter's display_coord_to_phy().
lv_indev_read_cb_t        g_touchRead = nullptr;
esp_lv_adapter_rotation_t g_rotation = ESP_LV_ADAPTER_ROTATE_270;
constexpr int32_t         PANEL_W = 720, PANEL_H = 1280;

void touchRead(lv_indev_t* indev, lv_indev_data_t* data) {
  g_touchRead(indev, data);
  int32_t px = data->point.x, py = data->point.y, x = px, y = py;
  px = px < 0 ? 0 : px >= PANEL_W ? PANEL_W - 1 : px;
  py = py < 0 ? 0 : py >= PANEL_H ? PANEL_H - 1 : py;
  switch (g_rotation) {
    case ESP_LV_ADAPTER_ROTATE_90:  x = py;                y = PANEL_W - 1 - px; break;
    case ESP_LV_ADAPTER_ROTATE_180: x = PANEL_W - 1 - px;  y = PANEL_H - 1 - py; break;
    case ESP_LV_ADAPTER_ROTATE_270: x = PANEL_H - 1 - py;  y = px;               break;
    default:                        x = px;                y = py;               break;
  }
  data->point.x = x;
  data->point.y = y;
}

void wrapTouch() {
  for (lv_indev_t* in = lv_indev_get_next(nullptr); in; in = lv_indev_get_next(in)) {
    if (lv_indev_get_type(in) != LV_INDEV_TYPE_POINTER || g_touchRead) continue;
    g_touchRead = lv_indev_get_read_cb(in);
    lv_indev_set_read_cb(in, touchRead);
  }
}

esp_lv_adapter_rotation_t adapterRotation(Orientation o) { return esp_lv_adapter_rotation_t(panelAngle(o)); }
}  // namespace

// ---- Too low to start ------------------------------------------------------------------
// Like a phone: if the battery can't run the OS, show an empty battery, then sleep and check for
// a charger every DEAD_RECHECK_S without lighting the screen. A charger lets it start at once:
// USB powers the board directly (the battery then only charges). Survives deep sleep only:
// pressing POWER (a real power cut) starts over with the battery screen. Running, it ends up
// here too: at 0% Power saves everything and calls PowerHw::shutDownEmpty() (below), and the
// flag it saves keeps a power cut from starting it again on an empty battery.
namespace {
RTC_NOINIT_ATTR uint32_t s_deadMagic;
RTC_NOINIT_ATTR float    s_deadVolts;
constexpr uint32_t DEAD_MAGIC = 0xDEADBA77;

float startupVolts() {                        // median of a few readings, nothing big running yet
  float v[7];
  for (float& x : v) {
    x = PowerHw::cellVolts();
    vTaskDelay(pdMS_TO_TICKS(15));
  }
  std::sort(v, v + 7);
  return v[3];
}

void backlightPinOff() {                      // held low through deep sleep
  gpio_reset_pin(BSP_LCD_BACKLIGHT);
  gpio_set_direction(BSP_LCD_BACKLIGHT, GPIO_MODE_OUTPUT);
  gpio_set_level(BSP_LCD_BACKLIGHT, 0);
}

// volts: the reading a charger's push is measured from; 0 = take the first check's reading (after
// running, the cell recovers a little once the load is gone, which must not look like a charger)
[[noreturn]] void sleepUntilCharger(float volts) {
  ESP_LOGW(TAG, "battery %.2f V: too low to start; checking for a charger every %lu s", volts,
           (unsigned long)DEAD_RECHECK_S);
  s_deadMagic = DEAD_MAGIC;
  s_deadVolts = volts;
  backlightPinOff();
  gpio_hold_en(BSP_LCD_BACKLIGHT);
#if SOC_GPIO_SUPPORT_HOLD_IO_IN_DSLP && !SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP
  gpio_deep_sleep_hold_en();
#endif
  esp_sleep_enable_timer_wakeup(uint64_t(DEAD_RECHECK_S) * 1000000ULL);
  esp_deep_sleep_start();
}
}  // namespace

void PowerHw::shutDownEmpty(float volts) {             // the power task, everything already saved
  Haptics::play(Haptics::Effect::Sleep);
  if (esp_lv_adapter_lock(-1) == ESP_OK) {
    DeadBatteryScreen::show(false);
    esp_lv_adapter_unlock();
  }
  bsp_display_brightness_set(60);
  vTaskDelay(pdMS_TO_TICKS(DEAD_SHOW_MS));
  bsp_display_brightness_set(0);
  ESP_LOGW(TAG, "battery empty (%.2f V under load): off until a charger", volts);
  sleepUntilCharger(0);
}

bool Display::setOrientation(Orientation o) {           // LVGL task, lock held
  lv_display_t* disp = lv_display_get_default();
  const esp_lv_adapter_rotation_t r = adapterRotation(o);
  if (!disp) return false;
  if (r != g_rotation) {
    const esp_err_t err = esp_lv_adapter_set_rotation(disp, r);
    if (err != ESP_OK) {
      ESP_LOGW(TAG, "rotation %d: %s", int(r), esp_err_to_name(err));
      return false;
    }
    g_rotation = r;
  }
  lv_obj_invalidate(lv_screen_active());                 // a 180 degree turn keeps the size: redraw anyway
  lv_obj_invalidate(lv_layer_top());
  return true;
}

bool Platform::inflate(const uint8_t* z, size_t zLen, uint8_t* out, size_t outLen) {
  uLongf n = outLen;
  return uncompress(out, &n, z, zLen) == Z_OK && n == outLen;
}

// ---- Platform (app/services/Platform.h) ----------------------------------------------
uint32_t    Platform::millis() { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }
const char* Platform::dataDir() { return "/data"; }
void*       Platform::allocLarge(size_t bytes) {
  void* p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return p ? p : malloc(bytes);
}
void Platform::freeLarge(void* p) { heap_caps_free(p); }
void Platform::log(const char* tag, const char* fmt, ...) {
  char buf[256];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  ESP_LOGI(tag, "%s", buf);
}

extern "C" void app_main() {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    err = nvs_flash_init();
  }
  ESP_ERROR_CHECK(err);

  // Battery first, before the screen and radios load it (see "Too low to start" above)
  backlightPinOff();
  gpio_hold_dis(BSP_LCD_BACKLIGHT);
  const bool recheck = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER && s_deadMagic == DEAD_MAGIC;
  s_deadMagic = 0;
  const float volts = startupVolts();
  bool charger = false;
  if (recheck && s_deadVolts <= 0) {                      // first check after shutting down: the baseline
    if (volts < START_RESUME_VOLTS) sleepUntilCharger(volts);
  } else if (recheck) {
    charger = volts - s_deadVolts >= 0.06f;               // a charger's push since the last check
    if (!BatteryEstimator::canStartNow(s_deadVolts, volts)) sleepUntilCharger(volts);   // back to sleep, screen dark
    ESP_LOGI(TAG, "battery %.2f V: %s", volts, charger ? "charger found, starting" : "recovered, starting");
  }
  mountStorage();

  bsp_display_cfg_t cfg{};
  cfg.lv_adapter_cfg  = ESP_LV_ADAPTER_DEFAULT_CONFIG();
  // 720x1280 portrait panel -> 1280x720 landscape. 270 puts the top of the UI at the board's
  // header end (90 was upside down in hand). Touch isn't rotated by the adapter, so its flags
  // must match: the adapter draws logical (x,y) at panel (y, 1279-x) for 270, so touch needs
  // y mirrored (on the 1280 axis) and then x/y swapped. For 90 it would be mirror_x + swap.
  cfg.rotation        = ESP_LV_ADAPTER_ROTATE_270;
  cfg.touch_flags.swap_xy  = 0;                         // raw panel coordinates: touchRead() turns them
  cfg.touch_flags.mirror_x = 0;
  cfg.touch_flags.mirror_y = 0;
  // Rotated in small chunks by the PPA as they're drawn, with three frame buffers (no tearing).
  // Needs the PPA hang fix in firmware/patches (build.sh applies it). DOUBLE_DIRECT also works
  // but rotates every change twice and waits for vsync: about 3x slower on full redraws.
  cfg.tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL;
  if (!bsp_display_start_with_config(&cfg)) {
    ESP_LOGE(TAG, "display failed to start");
    return;
  }
  // Not bsp_display_lock(): BSP 1.0.4 returns esp_lv_adapter_lock()'s esp_err_t as a bool, so it
  // says "false" exactly when it got the lock (ESP_OK is 0), and the lock is then never released.
  bool deadShown = false;
  // Shut itself down empty last time and not charged since (a press of POWER is a real power cut)
  const bool stayOff = !charger && !recheck && Power::mustStayOff(volts);
  if (stayOff) ESP_LOGW(TAG, "battery %.2f V: shut down empty and not charged since", volts);
  if (!charger && (BatteryEstimator::tooLowToStart(volts) || stayOff)) {
    if (esp_lv_adapter_lock(-1) == ESP_OK) {
      DeadBatteryScreen::show(false);
      esp_lv_adapter_unlock();
    }
    bsp_display_backlight_on();
    deadShown = true;
    for (uint32_t t = 0; t < DEAD_SHOW_MS && !charger; t += 250) {   // plugged in while it shows?
      vTaskDelay(pdMS_TO_TICKS(150));
      charger = startupVolts() - volts >= 0.06f;
    }
    if (!charger) {
      bsp_display_brightness_set(0);
      sleepUntilCharger(volts);
    }
    if (esp_lv_adapter_lock(-1) == ESP_OK) {
      DeadBatteryScreen::show(true);                                   // the bolt, then start
      esp_lv_adapter_unlock();
    }
    vTaskDelay(pdMS_TO_TICKS(1500));
  }
  // Not bsp_display_lock() (see above)
  if (esp_lv_adapter_lock(-1) == ESP_OK) {
    wrapTouch();
    Ui::begin();                                                        // loading screen on the next frame
    if (deadShown) DeadBatteryScreen::close();
    esp_lv_adapter_unlock();
  } else {
    ESP_LOGE(TAG, "couldn't take the LVGL lock");
  }
  bsp_display_backlight_on();
  xTaskCreatePinnedToCore(bootTask, "boot", 8192, nullptr, 4, nullptr, 0);
}
