#include "revd_ppa.h"

#include <cinttypes>
#include "driver/ppa.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

void revd_test_ppa_fill()
{
    constexpr char tag[] = "ppa_test";
    constexpr size_t width = 64;
    constexpr size_t height = 32;
    constexpr size_t pixels = width * height;
    auto* buffer = static_cast<uint16_t*>(heap_caps_aligned_calloc(
        64, pixels, sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT));
    if (!buffer) {
        ESP_LOGE(tag, "insufficient internal DMA memory for fill test");
        return;
    }

    ppa_client_config_t client_config{};
    client_config.oper_type = PPA_OPERATION_FILL;
    client_config.max_pending_trans_num = 1;
    ppa_client_handle_t client{};
    const esp_err_t registration = ppa_register_client(&client_config, &client);
    if (registration != ESP_OK) {
        ESP_LOGE(tag, "register fill client: %s", esp_err_to_name(registration));
        heap_caps_free(buffer);
        return;
    }

    // Each row is 128 bytes. Keep row zero as a guard outside the DMA fill.
    ppa_fill_oper_config_t fill{};
    fill.out.buffer = buffer;
    fill.out.buffer_size = pixels * sizeof(uint16_t);
    fill.out.pic_w = width;
    fill.out.pic_h = height;
    fill.out.block_offset_y = 1;
    fill.out.fill_cm = PPA_FILL_COLOR_MODE_RGB565;
    fill.fill_block_w = width;
    fill.fill_block_h = height - 1;
    fill.fill_argb_color.a = 255;
    fill.fill_argb_color.r = 255;
    fill.mode = PPA_TRANS_MODE_BLOCKING;
    const auto start = esp_timer_get_time();
    const esp_err_t status = ppa_do_fill(client, &fill);
    const auto elapsed = esp_timer_get_time() - start;
    if (status == ESP_OK) {
        size_t mismatches = 0;
        for (size_t i = 0; i < pixels; ++i) {
            const uint16_t expected = i < width ? 0 : 0xf800;
            mismatches += buffer[i] != expected;
        }
        if (mismatches) {
            ESP_LOGE(tag, "RGB565 fill: %zu pixel mismatches", mismatches);
        } else {
            ESP_LOGI(tag, "RGB565 fill verified: 64x31, blocking call %" PRId64 " us", elapsed);
        }
    } else {
        ESP_LOGE(tag, "fill operation: %s", esp_err_to_name(status));
    }
    const auto released = ppa_unregister_client(client);
    if (released != ESP_OK) ESP_LOGE(tag, "unregister: %s", esp_err_to_name(released));
    heap_caps_free(buffer);
}
