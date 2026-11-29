// Photo cache: JPEG on flash -> RGB565A8 image the size of the image well, corners
// already rounded through the alpha plane. Decoding is platform code (hardware JPEG on
// the P4, ImageIO in the simulator); scaling, cropping and the corner mask are here.
#include "Photos.h"
#include "Inventory.h"
#include "Platform.h"
#include <atomic>
#include <map>
#include <math.h>
#include <mutex>
#include <set>
#include <stdio.h>
#include <string.h>

namespace {
constexpr const char* TAG = "photos";
constexpr size_t PHOTO_BYTES  = size_t(Photos::W) * Photos::H * 3;     // RGB565 + A8
constexpr size_t CACHE_BUDGET = 16u * 1024 * 1024;                     // ~48 photos in PSRAM

struct Entry {
  lv_image_dsc_t dsc{};
  uint8_t*       data = nullptr;
};

std::mutex                   g_mutex;          // guards g_dirty (Cloud task vs UI)
std::set<std::string>        g_dirty;
std::map<std::string, Entry> g_cache;          // UI thread (and the boot thread before the UI uses it)
std::map<std::string, bool>  g_missing;        // barcode -> no usable file (don't retry every scan)
std::atomic<uint32_t>        g_revision{0};
size_t                       g_bytes = 0;

inline void unpack(uint16_t c, float& r, float& g, float& b) {
  r = float((c >> 11) & 31) * (255.f / 31);
  g = float((c >> 5) & 63) * (255.f / 63);
  b = float(c & 31) * (255.f / 31);
}

// Cover-fit, centre crop, bilinear. Runs once per photo, never per frame.
uint8_t* compose(const uint16_t* src, int32_t sw, int32_t sh) {
  auto* out = static_cast<uint8_t*>(Platform::allocLarge(PHOTO_BYTES));
  if (!out) return nullptr;
  auto* rgb = reinterpret_cast<uint16_t*>(out);
  uint8_t* alpha = out + size_t(Photos::W) * Photos::H * 2;
  const float scale = fmaxf(float(Photos::W) / sw, float(Photos::H) / sh);
  const float ox = (sw - Photos::W / scale) / 2, oy = (sh - Photos::H / scale) / 2;
  for (int32_t y = 0; y < Photos::H; ++y) {
    const float fy = fminf(fmaxf(oy + (y + 0.5f) / scale - 0.5f, 0), sh - 1.001f);
    const int32_t y0 = int32_t(fy);
    const float   wy = fy - y0;
    for (int32_t x = 0; x < Photos::W; ++x) {
      const float fx = fminf(fmaxf(ox + (x + 0.5f) / scale - 0.5f, 0), sw - 1.001f);
      const int32_t x0 = int32_t(fx);
      const float   wx = fx - x0;
      float c[4][3];
      const uint16_t* p = src + size_t(y0) * sw + x0;
      unpack(p[0], c[0][0], c[0][1], c[0][2]);
      unpack(p[1], c[1][0], c[1][1], c[1][2]);
      unpack(p[sw], c[2][0], c[2][1], c[2][2]);
      unpack(p[sw + 1], c[3][0], c[3][1], c[3][2]);
      float v[3];
      for (int k = 0; k < 3; ++k)
        v[k] = (c[0][k] * (1 - wx) + c[1][k] * wx) * (1 - wy) + (c[2][k] * (1 - wx) + c[3][k] * wx) * wy;
      rgb[size_t(y) * Photos::W + x] =
          uint16_t((uint16_t(v[0] * 31 / 255 + .5f) << 11) | (uint16_t(v[1] * 63 / 255 + .5f) << 5) |
                   uint16_t(v[2] * 31 / 255 + .5f));

      // Rounded corners: coverage of the corner circle, anti-aliased over one pixel
      float a = 1;
      const float R  = float(Photos::RADIUS);
      const float cx = x < R ? R : x >= Photos::W - R ? Photos::W - R : -1;
      const float cy = y < R ? R : y >= Photos::H - R ? Photos::H - R : -1;
      if (cx >= 0 && cy >= 0) a = fminf(fmaxf(R + 0.5f - hypotf(x + 0.5f - cx, y + 0.5f - cy), 0), 1);
      alpha[size_t(y) * Photos::W + x] = uint8_t(a * 255 + .5f);
    }
  }
  return out;
}

void drop(const std::string& barcode) {
  auto it = g_cache.find(barcode);
  if (it == g_cache.end()) return;
  Platform::freeLarge(it->second.data);
  g_bytes -= PHOTO_BYTES;
  g_cache.erase(it);
}

bool load(const std::string& barcode) {
  uint16_t* px = nullptr;
  int32_t   w = 0, h = 0;
  if (!Photos::decodeJpeg(Photos::filePath(barcode), &px, &w, &h)) return false;
  uint8_t* data = (w >= 2 && h >= 2) ? compose(px, w, h) : nullptr;
  Platform::freeLarge(px);
  if (!data) return false;
  drop(barcode);
  Entry& e = g_cache[barcode];
  e.data = data;
  e.dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
  e.dsc.header.cf     = LV_COLOR_FORMAT_RGB565A8;
  e.dsc.header.w      = Photos::W;
  e.dsc.header.h      = Photos::H;
  e.dsc.header.stride = Photos::W * 2;
  e.dsc.data_size     = PHOTO_BYTES;
  e.dsc.data          = data;
  g_bytes += PHOTO_BYTES;
  return true;
}

bool fileExists(const std::string& path) {
  FILE* f = fopen(path.c_str(), "rb");
  if (f) fclose(f);
  return f != nullptr;
}
}  // namespace

std::string Photos::filePath(const std::string& barcode) {
  std::string safe;
  for (char c : barcode) safe += (isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_') ? c : '_';
  return std::string(Platform::dataDir()) + "/items/" + safe + ".jpg";
}

void Photos::preload(void (*progress)(uint32_t, uint32_t)) {
  std::vector<std::string> codes;
  for (const auto& bh : Inventory::photoHashes())
    if (fileExists(filePath(bh.first))) codes.push_back(bh.first);
  const uint32_t total = static_cast<uint32_t>(codes.size());
  uint32_t done = 0, failed = 0;
  if (progress) progress(0, total);
  for (const std::string& code : codes) {
    if (g_bytes + PHOTO_BYTES <= CACHE_BUDGET && !load(code)) ++failed;
    if (progress) progress(++done, total);
  }
  BESS_LOG(TAG, "%u photos ready (%u KB), %u unreadable", static_cast<unsigned>(g_cache.size()),
           static_cast<unsigned>(g_bytes / 1024), static_cast<unsigned>(failed));
}

const lv_image_dsc_t* Photos::get(const std::string& barcode) {
  bool dirty;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    dirty = g_dirty.erase(barcode) > 0;
  }
  if (dirty) {
    drop(barcode);
    g_missing.erase(barcode);
  }
  auto it = g_cache.find(barcode);
  if (it != g_cache.end()) return &it->second.dsc;
  if (g_missing.count(barcode)) return nullptr;
  // Not preloaded. Make room by dropping the oldest-keyed photo if we're over budget.
  while (g_bytes + PHOTO_BYTES > CACHE_BUDGET && !g_cache.empty()) drop(g_cache.begin()->first);
  if (!load(barcode)) {
    g_missing[barcode] = true;
    return nullptr;
  }
  return &g_cache[barcode].dsc;
}

void Photos::changed(const std::string& barcode) {
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_dirty.insert(barcode);
  }
  ++g_revision;
}

uint32_t Photos::revision() { return g_revision.load(); }
