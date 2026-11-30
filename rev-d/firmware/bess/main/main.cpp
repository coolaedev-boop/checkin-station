// ============================================================================
//  AVTF B.E.S.S. v2026.2 on the ESP32-P4 (Waveshare ESP32-P4-WIFI6-Touch-LCD-5).
//
//  Core 1: LVGL (the BSP's adapter task) runs the whole UI; the panel is rotated to
//          1280x720 landscape by the PPA, not the CPU.
//  Core 0: boot, then Bluetooth (scanner), Wi-Fi and the Apps Script tasks.
//  The app itself (app/core, app/ui) is shared with the Mac simulator.
// ============================================================================
#include "Boot.h"
#include "Platform.h"
#include "Ui.h"
#include "bsp/esp-bsp.h"
#include "esp_lv_adapter.h"
#include "esp_heap_caps.h"
#include "esp_littlefs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>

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
}  // namespace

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
  mountStorage();

  bsp_display_cfg_t cfg{};
  cfg.lv_adapter_cfg  = ESP_LV_ADAPTER_DEFAULT_CONFIG();
  // 720x1280 portrait panel -> 1280x720 landscape. 270 puts the top of the UI at the board's
  // header end (90 was upside down in hand). Touch isn't rotated by the adapter, so its flags
  // must match: the adapter draws logical (x,y) at panel (y, 1279-x) for 270, so touch needs
  // y mirrored (on the 1280 axis) and then x/y swapped. For 90 it would be mirror_x + swap.
  cfg.rotation        = ESP_LV_ADAPTER_ROTATE_270;
  cfg.touch_flags.swap_xy  = 1;
  cfg.touch_flags.mirror_x = 0;
  cfg.touch_flags.mirror_y = 1;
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
  if (esp_lv_adapter_lock(-1) == ESP_OK) {
    Ui::begin();                                                        // loading screen on the next frame
    esp_lv_adapter_unlock();
  } else {
    ESP_LOGE(TAG, "couldn't take the LVGL lock");
  }
  bsp_display_backlight_on();
  xTaskCreatePinnedToCore(bootTask, "boot", 8192, nullptr, 4, nullptr, 0);
}
