// Loading screen (Figma "LoadingScreen"): the dithered pink background, three stacked waves
// that drift sideways, a 10-segment progress bar, the photo count and the logo.
//
// Why it's cheap at 60 fps: the waves are two strip images generated at boot that hold one
// and a bit periods of the wave. Moving them is a copy, and only the strips' rows are redrawn
// each frame. The background (Backgrounds::loading) is the pre-dithered dot pattern; it has to stay
// still while the wave moves, so the upper strip is transparent above the top wave edge
// (RGB565A8) and the lower strip, which only ever holds the solid bands, is plain opaque
// RGB565. Both strips are freed when the screen closes.
#include "Config.h"
#include "Device.h"
#include "Platform.h"
#include "Screens.h"
#include "Theme.h"
#include "Backgrounds.h"
#include "src/lvgl_private.h"   // lv_image_cache_drop
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace Theme;

namespace LoadingScreen {
namespace {
// Figma: wave group at y 277; top band #FF8585, middle #FFB2B2 79 px lower, white 149.5 px lower.
// The design's crest is at x≈395 (y 307) and trough at x≈905 (y 473): a period of 1020 px.
// Portrait: the same waves 540 px lower, under the bar (make_assets.py LOADING_BOTTOM_P).
constexpr int32_t PERIOD  = 1020;
constexpr float   AMPLITUDE = 83.f, CREST_X = 395.f;
constexpr float   BAND2 = 79.f, BAND3 = 149.5f;
float   g_midY = 390.f;
int32_t g_topY = 0, g_splitY = 0, g_stripW = 0;   // first row the top edge touches; below split the top band covers every column
const lv_image_dsc_t* g_bgDsc = nullptr;
constexpr uint32_t DRIFT_MS = 8000;                         // one period per 8 s (~2 px per frame)
constexpr int SEGMENTS = 10;

const uint8_t BAYER[64] = {0, 32, 8, 40, 2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26, 12, 44, 4, 36, 14, 46, 6, 38,
                           60, 28, 52, 20, 62, 30, 54, 22, 3, 35, 11, 43, 1, 33, 9, 41, 51, 19, 59, 27, 49, 17, 57, 25,
                           15, 47, 7, 39, 13, 45, 5, 37, 63, 31, 55, 23, 61, 29, 53, 21};

struct Rgb { float r, g, b; };

lv_obj_t*      g_screen = nullptr;
lv_obj_t*      g_upper = nullptr;                          // TOP_Y..SPLIT_Y, transparent above the wave
lv_obj_t*      g_lower = nullptr;                          // SPLIT_Y..bottom of the background image
lv_obj_t*      g_segments[SEGMENTS] = {};
lv_obj_t*      g_percent = nullptr;
lv_obj_t*      g_count = nullptr;
lv_obj_t*      g_countLabel = nullptr;
lv_timer_t*    g_poll = nullptr;
lv_image_dsc_t g_upperDsc{}, g_lowerDsc{};
uint8_t*       g_upperPx = nullptr;
uint16_t*      g_lowerPx = nullptr;
uint32_t       g_shownAt = 0;
int            g_litShown = -1;
void (*g_onDone)() = nullptr;

inline uint16_t pack(Rgb c, int x, int y) {               // RGB565 with Bayer 8x8 dither
  const float t = (BAYER[(y & 7) * 8 + (x & 7)] + 0.5f) / 64.f;
  auto q = [t](float v, int levels) { int n = int(v * levels / 255.f + t); return n > levels ? levels : n; };
  return uint16_t((q(c.r, 31) << 11) | (q(c.g, 63) << 5) | q(c.b, 31));
}

Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

// Rounded zig-zag: straight flanks, round crest and trough, like the Figma path
float waveTop(float x) {
  constexpr float K = 0.965f;
  const float c = cosf(2.f * float(M_PI) * (x - CREST_X) / PERIOD);
  return g_midY - AMPLITUDE * asinf(K * c) / asinf(K);
}

int32_t bottomY() { return int32_t(g_bgDsc->header.h); }   // the white wave covers the rest

void makeImages() {
  g_midY   = portrait() ? 930.f : 390.f;
  g_topY   = int32_t(g_midY - AMPLITUDE) - 1;
  g_splitY = int32_t(g_midY + AMPLITUDE) + 2;
  g_stripW = screenW() + PERIOD;
  const int32_t STRIP_W = g_stripW, TOP_Y = g_topY, SPLIT_Y = g_splitY;
  const int32_t upperH = SPLIT_Y - TOP_Y, lowerH = bottomY() - SPLIT_Y;
  g_upperPx = static_cast<uint8_t*>(Platform::allocLarge(size_t(STRIP_W) * upperH * 3));
  g_lowerPx = static_cast<uint16_t*>(Platform::allocLarge(size_t(STRIP_W) * lowerH * 2));
  if (!g_upperPx || !g_lowerPx) return;
  uint16_t* upperColor = reinterpret_cast<uint16_t*>(g_upperPx);
  uint8_t*  upperAlpha = g_upperPx + size_t(STRIP_W) * upperH * 2;   // RGB565A8: colors, then alphas

  // Per column, three edges; each pixel takes the band colors by how much of it lies below
  // each edge. Above the top edge it's transparent, so the dot pattern shows through.
  const Rgb band1{255, 133, 133}, band2{255, 178, 178}, white{255, 255, 255};
  for (int32_t x = 0; x < STRIP_W; ++x) {
    const float e0 = waveTop(x + .5f), e1 = e0 + BAND2, e2 = e0 + BAND3;
    for (int32_t y = TOP_Y; y < bottomY(); ++y) {
      auto below = [y](float e) { const float c = float(y) + 1.f - e; return c < 0 ? 0.f : c > 1 ? 1.f : c; };
      const Rgb c = mix(mix(band1, band2, below(e1)), white, below(e2));
      if (y < SPLIT_Y) {
        const size_t i = size_t(y - TOP_Y) * STRIP_W + x;
        upperColor[i] = pack(c, x, y);
        upperAlpha[i] = uint8_t(lroundf(below(e0) * 255.f));
      } else {
        g_lowerPx[size_t(y - SPLIT_Y) * STRIP_W + x] = pack(c, x, y);
      }
    }
  }
  auto fill = [STRIP_W](lv_image_dsc_t& d, const void* px, lv_color_format_t cf, int32_t h, uint32_t bytesPerPx) {
    d.header.magic  = LV_IMAGE_HEADER_MAGIC;
    d.header.cf     = cf;
    d.header.w      = STRIP_W;
    d.header.h      = h;
    d.header.stride = STRIP_W * 2;
    d.data_size     = uint32_t(STRIP_W) * h * bytesPerPx;
    d.data          = static_cast<const uint8_t*>(px);
  };
  fill(g_upperDsc, g_upperPx, LV_COLOR_FORMAT_RGB565A8, upperH, 3);
  fill(g_lowerDsc, g_lowerPx, LV_COLOR_FORMAT_RGB565, lowerH, 2);
}

void setX(void*, int32_t v) {                              // both strips move as one
  lv_obj_set_x(g_upper, v);
  lv_obj_set_x(g_lower, v);
}

void poll(lv_timer_t*) {
  const Boot::Progress p = Boot::progress();
  const int lit = (p.percent + 5) / 10;                    // 0-10 segments
  if (lit != g_litShown) {
    g_litShown = lit;
    // Unlit = red at 10% over white, as a solid color (no translucent layers to blend)
    for (int i = 0; i < SEGMENTS; ++i) lv_obj_set_style_bg_color(g_segments[i], color(i < lit ? RED_PURE : 0xFFE6E6), 0);
  }
  char buf[32];
  snprintf(buf, sizeof(buf), "%u%%", unsigned(p.percent));
  setTextIfChanged(g_percent, buf);
  if (p.photosTotal) snprintf(buf, sizeof(buf), "%u/%u", unsigned(p.photosDone), unsigned(p.photosTotal));
  else buf[0] = '\0';
  setTextIfChanged(g_count, buf);
  setTextIfChanged(g_countLabel, p.photosTotal ? "Images Loaded" : p.finished ? "Ready" : "Getting ready");

  if (p.finished && Platform::millis() - g_shownAt >= LOADING_MIN_MS) {
    lv_timer_delete(g_poll);
    g_poll = nullptr;
    void (*done)() = g_onDone;
    if (done) done();                                      // loads the app screen
    lv_obj_delete(g_screen);                               // also stops the wave animation
    g_screen = nullptr;
    lv_image_cache_drop(&g_upperDsc);
    lv_image_cache_drop(&g_lowerDsc);
    Platform::freeLarge(g_upperPx);
    Platform::freeLarge(g_lowerPx);
    g_upperPx = nullptr;
    g_lowerPx = nullptr;
    g_upper = g_lower = nullptr;
    Backgrounds::releaseLoading();
  }
}
}  // namespace

void show(void (*onDone)()) {
  g_onDone  = onDone;
  g_shownAt = Platform::millis();
  const bool P = portrait();
  g_bgDsc   = Backgrounds::loading(P);
  makeImages();
  BESS_LOG("loading", "wave %s in %lu ms", g_upperPx && g_lowerPx ? "ready" : "MISSING",
           static_cast<unsigned long>(Platform::millis() - g_shownAt));

  g_screen = lv_obj_create(nullptr);
  lv_obj_remove_style_all(g_screen);
  lv_obj_remove_flag(g_screen, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(g_screen, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(g_screen, LV_OPA_COVER, 0);
  image(g_screen, g_bgDsc, 0, 0);
  rect(g_screen, 0, bottomY(), screenW(), screenH() - bottomY(), WHITE, 0);
  if (g_upperPx && g_lowerPx) {
    g_upper = image(g_screen, &g_upperDsc, 0, g_topY);
    g_lower = image(g_screen, &g_lowerDsc, 0, g_splitY);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, g_upper);
    lv_anim_set_exec_cb(&a, setX);
    lv_anim_set_values(&a, 0, -PERIOD);
    lv_anim_set_duration(&a, DRIFT_MS);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_start(&a);
  }

  icon(g_screen, &img_loading_text, P ? (720 - 434) / 2 : 423, P ? 420 : 198, BLACK);

  // Progress pill (Figma "Rectangle 1": 1064x44 at 108,334, outside stroke) with the
  // consistent border, sized so its outer edge stays where the design has it. Portrait:
  // 624 wide at 48,600 with narrower segments.
  const int32_t px = P ? 48 : 108, py = P ? 600 : 334, pw = P ? 624 : 1064;
  const int32_t segX = px + 10, segDX = P ? 47 : 92, segW = P ? 42 : 85;
  rect(g_screen, px - BORDER, py - BORDER, pw + 2 * BORDER, 44 + 2 * BORDER, WHITE, 25, BORDER, RED_DARK);
  for (int i = 0; i < SEGMENTS; ++i) g_segments[i] = rect(g_screen, segX + segDX * i, py + 5, segW, 34, 0xFFE6E6, 10);
  g_percent = text(g_screen, "0%", F_BOLD_40, BLACK, px + pw - 132, py - 3, 108, LV_LABEL_LONG_MODE_CLIP);
  lv_obj_set_style_text_align(g_percent, LV_TEXT_ALIGN_RIGHT, 0);

  // Photo count pill (Figma "Rectangle 12": 419x48 at 699,389: right side, under the bar)
  const int32_t cx = px + pw - 54 - 419, cy = py + 55;
  lv_obj_t* pill = rect(g_screen, cx - BORDER, cy - BORDER, 419 + 2 * BORDER, 48 + 2 * BORDER, WHITE, 27, BORDER, RED_DARK);
  lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(pill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  lv_obj_set_style_pad_column(pill, 10, 0);
  lv_obj_set_style_pad_bottom(pill, 6, 0);
  g_count = text(pill, "", F_SEMI_16, BLACK, 0, 0);
  lv_obj_set_style_pad_bottom(g_count, 4, 0);
  g_countLabel = text(pill, "Getting ready", F_BOLD_32, BLACK, 0, 0);

  image(g_screen, &img_logo_group, P ? 720 - 212 : 1060, P ? 1280 - 167 : 553);

  lv_screen_load(g_screen);
  g_poll = lv_timer_create(poll, 33, nullptr);
  poll(g_poll);
}
}  // namespace LoadingScreen
