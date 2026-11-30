#include "Backgrounds.h"
#include "Platform.h"
#include "assets.h"
#include "src/lvgl_private.h"   // lv_image_cache_drop

namespace Backgrounds {
namespace {
const bess_packed_image_t* const LANDSCAPE[] = {&zimg_bg_app, &zimg_bg_signin, &zimg_tabs_check_in,
                                                &zimg_tabs_check_out, &zimg_tabs_none};
const bess_packed_image_t* const PORTRAIT[] = {&zimg_bg_app_p, &zimg_bg_signin_p, &zimg_tabs_check_in_p,
                                               &zimg_tabs_check_out_p, &zimg_tabs_none_p};
static_assert(sizeof(LANDSCAPE) / sizeof(LANDSCAPE[0]) == size_t(Bg::Count), "one per Bg");

lv_image_dsc_t g_dsc[size_t(Bg::Count)] = {};
uint8_t*       g_px[size_t(Bg::Count)] = {};
int            g_set = -1;                    // described: 0 landscape, 1 portrait
bool           g_filled = false;
lv_image_dsc_t g_loadingDsc{};
uint8_t*       g_loadingPx = nullptr;

void release(lv_image_dsc_t& d, uint8_t*& px) {
  if (px) {
    lv_image_cache_drop(&d);
    Platform::freeLarge(px);
    px = nullptr;
  }
  d.data = nullptr;
  d.data_size = 0;
}

void header(const bess_packed_image_t& p, lv_image_dsc_t& d) {
  d.header.magic  = LV_IMAGE_HEADER_MAGIC;
  d.header.cf     = p.cf;
  d.header.flags  = 0;
  d.header.w      = p.w;
  d.header.h      = p.h;
  d.header.stride = p.stride;
}

bool unpack(const bess_packed_image_t& p, lv_image_dsc_t& d, uint8_t*& px) {
  release(d, px);
  header(p, d);
  px = static_cast<uint8_t*>(Platform::allocLarge(p.size));
  if (!px) return false;
  if (!Platform::inflate(p.z, p.zsize, px, p.size)) {
    Platform::freeLarge(px);
    px = nullptr;
    return false;
  }
  d.data_size = p.size;
  d.data      = px;
  return true;
}

const bess_packed_image_t* const* set() { return g_set == 1 ? PORTRAIT : LANDSCAPE; }
}  // namespace

void describe(bool portrait) {
  if (g_set == int(portrait)) return;
  for (size_t i = 0; i < size_t(Bg::Count); ++i) {
    release(g_dsc[i], g_px[i]);                 // the old set first: less peak PSRAM
    lv_image_header_cache_drop(&g_dsc[i]);
  }
  g_set = int(portrait);
  g_filled = false;
  for (size_t i = 0; i < size_t(Bg::Count); ++i) header(*set()[i], g_dsc[i]);
}

bool fill() {
  if (g_set < 0) return false;
  if (g_filled) return true;
  const uint32_t t0 = Platform::millis();
  bool ok = true;
  for (size_t i = 0; i < size_t(Bg::Count); ++i) ok = unpack(*set()[i], g_dsc[i], g_px[i]) && ok;
  g_filled = ok;
  BESS_LOG("ui", "%s backgrounds %s in %lu ms", g_set ? "portrait" : "landscape", ok ? "ready" : "FAILED",
           static_cast<unsigned long>(Platform::millis() - t0));
  return ok;
}

bool prepare(bool portrait) {
  describe(portrait);
  return fill();
}

const lv_image_dsc_t* get(Bg b) { return &g_dsc[size_t(b)]; }

const lv_image_dsc_t* loading(bool portrait) {
  unpack(portrait ? zimg_bg_loading_p : zimg_bg_loading, g_loadingDsc, g_loadingPx);
  return &g_loadingDsc;
}

void releaseLoading() { release(g_loadingDsc, g_loadingPx); }
}  // namespace Backgrounds
