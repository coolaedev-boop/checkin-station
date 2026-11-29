// Loading screen (Figma "LoadingScreen"): the pink gradient, three stacked waves that
// drift sideways, a 10-segment progress bar, the photo count and the logo.
//
// Why it's cheap at 60 fps: the waves are one strip image generated at boot that holds
// one and a bit periods of the wave over the gradient. Moving it is a plain copy of an
// opaque image, and only the strip's rows are redrawn each frame. The strip and the
// background are ordered-dithered when they're generated, so the gradient doesn't band
// in 16-bit color. Both buffers are freed when the screen closes.
#include "Config.h"
#include "Device.h"
#include "Platform.h"
#include "Screens.h"
#include "Theme.h"
#include "src/lvgl_private.h"   // lv_image_cache_drop
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace Theme;

namespace LoadingScreen {
namespace {
// Figma: wave group at y 277; top band #FF8585, middle #FFB2B2 79 px lower, white 149.5 px lower.
// The design's crest is at x≈395 (y 307) and trough at x≈905 (y 473): a period of 1020 px.
constexpr int32_t PERIOD  = 1020;
constexpr int32_t STRIP_Y = 296, STRIP_H = 336;            // every row the wave edges ever touch
constexpr int32_t STRIP_W = SCREEN_W + PERIOD;
constexpr float   MID_Y = 390.f, AMPLITUDE = 83.f, CREST_X = 395.f;
constexpr float   BAND2 = 79.f, BAND3 = 149.5f;
constexpr uint32_t DRIFT_MS = 8000;                         // one period per 8 s (~2 px per frame)
constexpr int SEGMENTS = 10;

const uint8_t BAYER[64] = {0, 32, 8, 40, 2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26, 12, 44, 4, 36, 14, 46, 6, 38,
                           60, 28, 52, 20, 62, 30, 54, 22, 3, 35, 11, 43, 1, 33, 9, 41, 51, 19, 59, 27, 49, 17, 57, 25,
                           15, 47, 7, 39, 13, 45, 5, 37, 63, 31, 55, 23, 61, 29, 53, 21};

struct Rgb { float r, g, b; };

lv_obj_t*      g_screen = nullptr;
lv_obj_t*      g_strip = nullptr;
lv_obj_t*      g_segments[SEGMENTS] = {};
lv_obj_t*      g_percent = nullptr;
lv_obj_t*      g_count = nullptr;
lv_obj_t*      g_countLabel = nullptr;
lv_timer_t*    g_poll = nullptr;
lv_image_dsc_t g_bgDsc{}, g_stripDsc{};
uint16_t*      g_bgPx = nullptr;
uint16_t*      g_stripPx = nullptr;
uint32_t       g_shownAt = 0;
int            g_litShown = -1;
void (*g_onDone)() = nullptr;

inline uint16_t pack(Rgb c, int x, int y) {               // RGB565 with Bayer 8x8 dither
  const float t = (BAYER[(y & 7) * 8 + (x & 7)] + 0.5f) / 64.f;
  auto q = [t](float v, int levels) { int n = int(v * levels / 255.f + t); return n > levels ? levels : n; };
  return uint16_t((q(c.r, 31) << 11) | (q(c.g, 63) << 5) | q(c.b, 31));
}

Rgb gradient(float y) {                                    // Figma "Background": white -> #FFBEBE, top to bottom
  const float t = y / SCREEN_H;
  return {255.f, 255.f - 65.f * t, 255.f - 65.f * t};
}

Rgb mix(Rgb a, Rgb b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

// Rounded zig-zag: straight flanks, round crest and trough, like the Figma path
float waveTop(float x) {
  constexpr float K = 0.965f;
  const float c = cosf(2.f * float(M_PI) * (x - CREST_X) / PERIOD);
  return MID_Y - AMPLITUDE * asinf(K * c) / asinf(K);
}

void makeImages() {
  g_bgPx    = static_cast<uint16_t*>(Platform::allocLarge(size_t(SCREEN_W) * SCREEN_H * 2));
  g_stripPx = static_cast<uint16_t*>(Platform::allocLarge(size_t(STRIP_W) * STRIP_H * 2));
  if (!g_bgPx || !g_stripPx) return;

  // Background: gradient down to the strip, white below it (under the white wave)
  for (int32_t y = 0; y < SCREEN_H; ++y) {
    const Rgb c = y < STRIP_Y + STRIP_H ? gradient(y + .5f) : Rgb{255, 255, 255};
    for (int32_t x = 0; x < SCREEN_W; ++x) g_bgPx[size_t(y) * SCREEN_W + x] = pack(c, x, y);
  }

  // Strip: per column, three edges; each pixel blends by how much of it lies below each edge
  const Rgb band1{255, 133, 133}, band2{255, 178, 178}, white{255, 255, 255};
  for (int32_t x = 0; x < STRIP_W; ++x) {
    const float e0 = waveTop(x + .5f), e1 = e0 + BAND2, e2 = e0 + BAND3;
    for (int32_t r = 0; r < STRIP_H; ++r) {
      const float y = float(STRIP_Y + r);
      auto below = [y](float e) { const float c = y + 1.f - e; return c < 0 ? 0.f : c > 1 ? 1.f : c; };
      const float c0 = below(e0), c1 = below(e1), c2 = below(e2);
      Rgb c = mix(gradient(y + .5f), band1, c0);
      c = mix(c, band2, c1);
      c = mix(c, white, c2);
      g_stripPx[size_t(r) * STRIP_W + x] = pack(c, x, STRIP_Y + r);
    }
  }
  auto fill = [](lv_image_dsc_t& d, void* px, int32_t w, int32_t h) {
    d.header.magic  = LV_IMAGE_HEADER_MAGIC;
    d.header.cf     = LV_COLOR_FORMAT_RGB565;
    d.header.w      = w;
    d.header.h      = h;
    d.header.stride = w * 2;
    d.data_size     = uint32_t(w) * h * 2;
    d.data          = static_cast<const uint8_t*>(px);
  };
  fill(g_bgDsc, g_bgPx, SCREEN_W, SCREEN_H);
  fill(g_stripDsc, g_stripPx, STRIP_W, STRIP_H);
}

void setX(void* obj, int32_t v) { lv_obj_set_x(static_cast<lv_obj_t*>(obj), v); }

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
    lv_image_cache_drop(&g_bgDsc);
    lv_image_cache_drop(&g_stripDsc);
    Platform::freeLarge(g_bgPx);
    Platform::freeLarge(g_stripPx);
    g_bgPx = g_stripPx = nullptr;
  }
}
}  // namespace

void show(void (*onDone)()) {
  g_onDone  = onDone;
  g_shownAt = Platform::millis();
  makeImages();

  g_screen = lv_obj_create(nullptr);
  lv_obj_remove_style_all(g_screen);
  lv_obj_remove_flag(g_screen, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(g_screen, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(g_screen, LV_OPA_COVER, 0);
  if (g_bgPx) image(g_screen, &g_bgDsc, 0, 0);
  if (g_stripPx) {
    g_strip = image(g_screen, &g_stripDsc, 0, STRIP_Y);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, g_strip);
    lv_anim_set_exec_cb(&a, setX);
    lv_anim_set_values(&a, 0, -PERIOD);
    lv_anim_set_duration(&a, DRIFT_MS);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_start(&a);
  }

  icon(g_screen, &img_loading_text, 423, 198, BLACK);

  // Progress pill (Figma "Rectangle 1": 1064x44 at 108,334, outside stroke) with the
  // consistent 3 px border, sized so its outer edge stays where the design has it.
  rect(g_screen, 108 - BORDER, 334 - BORDER, 1064 + 2 * BORDER, 44 + 2 * BORDER, WHITE, 25, BORDER, RED_DARK);
  for (int i = 0; i < SEGMENTS; ++i) g_segments[i] = rect(g_screen, 118 + 92 * i, 339, 85, 34, 0xFFE6E6, 10);
  g_percent = text(g_screen, "0%", F_BOLD_40, BLACK, 1040, 331, 108, LV_LABEL_LONG_MODE_CLIP);
  lv_obj_set_style_text_align(g_percent, LV_TEXT_ALIGN_RIGHT, 0);

  // Photo count pill (Figma "Rectangle 12": 419x48 at 699,389)
  lv_obj_t* pill = rect(g_screen, 699 - BORDER, 389 - BORDER, 419 + 2 * BORDER, 48 + 2 * BORDER, WHITE, 27, BORDER, RED_DARK);
  lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(pill, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
  lv_obj_set_style_pad_column(pill, 10, 0);
  lv_obj_set_style_pad_bottom(pill, 6, 0);
  g_count = text(pill, "", F_SEMI_16, BLACK, 0, 0);
  lv_obj_set_style_pad_bottom(g_count, 4, 0);
  g_countLabel = text(pill, "Getting ready", F_BOLD_32, BLACK, 0, 0);

  image(g_screen, &img_logo_group, 1060, 553);

  lv_screen_load(g_screen);
  g_poll = lv_timer_create(poll, 33, nullptr);
  poll(g_poll);
}
}  // namespace LoadingScreen
