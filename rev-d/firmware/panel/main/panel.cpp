#include <cinttypes>

#include "bsp/esp-bsp.h"
#include "display_test.hpp"
#include "esp_log.h"
#include "read_probe.hpp"

namespace {
constexpr char tag[] = "rev_d_panel";
terminal::DisplayTest test_screen;
unsigned char scratch[4096];

void check_card()
{
    const esp_err_t result = bsp_sdcard_mount();
    if (result != ESP_OK) {
        ESP_LOGW(tag, "SD mount: %s", esp_err_to_name(result));
        return;
    }
    const auto probe = revd::read_probe(BSP_SD_MOUNT_POINT "/probe.bin", scratch);
    if (probe.status == revd::ReadProbe::Status::complete) {
        ESP_LOGI(tag, "probe.bin bytes=%" PRIu64 " crc32=%08" PRIx32, probe.bytes, probe.crc32);
    } else {
        ESP_LOGW(tag, "probe.bin status=%d errno=%d", static_cast<int>(probe.status), probe.error_number);
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(bsp_sdcard_unmount());
}
}

extern "C" void app_main()
{
    bsp_display_cfg_t config{};
    config.lv_adapter_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    config.rotation = ESP_LV_ADAPTER_ROTATE_90;
    config.tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_TRIPLE_PARTIAL;
    if (!bsp_display_start_with_config(&config)) {
        ESP_LOGE(tag, "Display initialization failed");
        return;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(bsp_display_backlight_on());
    if (bsp_display_lock(-1)) {
        test_screen.mount(lv_screen_active());
        bsp_display_unlock();
    }
    check_card();
}
