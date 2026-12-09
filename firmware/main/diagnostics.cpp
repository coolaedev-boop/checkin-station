#include <cinttypes>

#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "revd_ppa.h"

namespace {
constexpr char tag[] = "rev_d";

void report_heap(const char* name, uint32_t caps)
{
    multi_heap_info_t info{};
    heap_caps_get_info(&info, caps | MALLOC_CAP_8BIT);
    ESP_LOGI(tag, "%s free=%zu largest=%zu low_water=%zu bytes", name,
             info.total_free_bytes, info.largest_free_block, info.minimum_free_bytes);
}
}

extern "C" void app_main()
{
    esp_chip_info_t chip{};
    esp_chip_info(&chip);
    ESP_LOGI(tag, "target=%s silicon=%u.%u cores=%u idf=%s reset_reason=%d",
             CONFIG_IDF_TARGET, chip.revision / 100, chip.revision % 100, chip.cores,
             esp_get_idf_version(), static_cast<int>(esp_reset_reason()));

    uint32_t flash_bytes{};
    const esp_err_t status = esp_flash_get_physical_size(nullptr, &flash_bytes);
    if (status == ESP_OK) {
        ESP_LOGI(tag, "flash_physical=%" PRIu32 " bytes", flash_bytes);
    } else {
        ESP_LOGE(tag, "flash size probe: %s", esp_err_to_name(status));
    }
    ESP_LOGI(tag, "psram_initialized=%zu bytes", esp_psram_get_size());
    report_heap("internal", MALLOC_CAP_INTERNAL);
    report_heap("external", MALLOC_CAP_SPIRAM);
    revd_test_ppa_fill();
}
