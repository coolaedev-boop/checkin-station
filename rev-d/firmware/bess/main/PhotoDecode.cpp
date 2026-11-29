// Photos::decodeJpeg on the P4: the hardware JPEG decoder straight to RGB565 in PSRAM.
// (Baseline JPEGs only; a progressive one fails and the well shows "No photo yet".)
#include "Photos.h"
#include "Platform.h"
#include "driver/jpeg_decode.h"
#include "esp_log.h"
#include <mutex>
#include <stdio.h>
#include <string.h>

namespace {
constexpr char TAG[] = "jpeg";
constexpr size_t MAX_FILE = 3 * 1024 * 1024;
std::mutex            g_mutex;
jpeg_decoder_handle_t g_engine = nullptr;
}  // namespace

bool Photos::decodeJpeg(const std::string& path, uint16_t** pixels, int32_t* w, int32_t* h) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_engine) {
    jpeg_decode_engine_cfg_t ecfg{};
    ecfg.timeout_ms = 500;
    if (jpeg_new_decoder_engine(&ecfg, &g_engine) != ESP_OK) return false;
  }
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  const long len = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (len <= 0 || static_cast<size_t>(len) > MAX_FILE) {
    fclose(f);
    return false;
  }
  jpeg_decode_memory_alloc_cfg_t inCfg{};
  inCfg.buffer_direction = JPEG_DEC_ALLOC_INPUT_BUFFER;
  size_t inCap = 0;
  auto* in = static_cast<uint8_t*>(jpeg_alloc_decoder_mem(len, &inCfg, &inCap));
  const bool read = in && fread(in, 1, len, f) == static_cast<size_t>(len);
  fclose(f);
  if (!read) {
    free(in);
    return false;
  }

  bool ok = false;
  jpeg_decode_picture_info_t info{};
  if (jpeg_decoder_get_info(in, len, &info) == ESP_OK && info.width && info.height) {
    // The engine writes whole MCUs: round the buffer up to 16 px each way
    const uint32_t pw = (info.width + 15) & ~15u, ph = (info.height + 15) & ~15u;
    jpeg_decode_memory_alloc_cfg_t outCfg{};
    outCfg.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER;
    size_t outCap = 0;
    auto* out = static_cast<uint8_t*>(jpeg_alloc_decoder_mem(pw * ph * 2, &outCfg, &outCap));
    jpeg_decode_cfg_t dcfg{};
    dcfg.output_format = JPEG_DECODE_OUT_FORMAT_RGB565;
    dcfg.rgb_order     = JPEG_DEC_RGB_ELEMENT_ORDER_BGR;   // little-endian RGB565, as LVGL wants
    dcfg.conv_std      = JPEG_YUV_RGB_CONV_STD_BT601;
    uint32_t outSize = 0;
    if (out && jpeg_decoder_process(g_engine, &dcfg, in, len, out, outCap, &outSize) == ESP_OK) {
      // Tight rows for Photos::compose (stride == width); copy out of the DMA buffer
      auto* tight = static_cast<uint16_t*>(Platform::allocLarge(size_t(info.width) * info.height * 2));
      if (tight) {
        for (uint32_t y = 0; y < info.height; ++y)
          memcpy(tight + size_t(y) * info.width, out + size_t(y) * pw * 2, size_t(info.width) * 2);
        *pixels = tight;
        *w = static_cast<int32_t>(info.width);
        *h = static_cast<int32_t>(info.height);
        ok = true;
      }
    } else {
      ESP_LOGW(TAG, "can't decode %s (progressive JPEG?)", path.c_str());
    }
    free(out);
  }
  free(in);
  return ok;
}
