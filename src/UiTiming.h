#pragma once
// ============================================================================
//  UiTiming: opt-in timing of the UI loop, for measuring on the real board.
//
//  Off by default (compiles to nothing). Turn it on with a build flag in
//  platformio.ini:   -DUI_TIMING_DIAG=1   report only windows with a slow pass
//                    -DUI_TIMING_DIAG=2   report every window
//
//  Each loop pass is split into: Serial input, Ui::update() (scans, data
//  changes, list rebuilds), and lv_timer_handler() (layout + render + flush).
//  The flush part is time spent inside the display's flush callback, which is
//  where the CPU waits on SPI. One line at most every UI_TIMING_PERIOD_MS, so
//  the report can't become its own stall:
//
//  [ui-timing] 5000ms 742 passes, 3 >30000us | max us: serial 12 ui 41230 lvgl 18200 flush 1130 |
//              avg us: ui 310 lvgl 2100 | flushes 96, 1104us each
//
//  These are pass times, not frame rates: a pass that draws nothing is fast.
//  Plain C++ (no Arduino, no LVGL), so the host tests can drive it.
// ============================================================================
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifndef UI_TIMING_DIAG
#define UI_TIMING_DIAG 0
#endif
#ifndef UI_TIMING_PERIOD_MS
#define UI_TIMING_PERIOD_MS 5000      // one report window
#endif
#ifndef UI_TIMING_SLOW_US
#define UI_TIMING_SLOW_US 30000       // a pass longer than this counts as slow (~2 frames at 60 Hz)
#endif

namespace UiTiming {
class Window {
 public:
  explicit Window(uint32_t periodMs = UI_TIMING_PERIOD_MS, uint32_t slowUs = UI_TIMING_SLOW_US,
                  bool everyWindow = UI_TIMING_DIAG >= 2)
      : periodMs_(periodMs), slowUs_(slowUs), everyWindow_(everyWindow) {}

  // One loop pass. flushUs/flushMaxUs/flushes: time in the flush callback during lvglUs.
  void addPass(uint32_t serialUs, uint32_t uiUs, uint32_t lvglUs, uint32_t flushUs, uint32_t flushMaxUs,
               uint32_t flushes) {
    ++passes_;
    const uint32_t total = serialUs + uiUs + lvglUs;
    if (total > slowUs_) ++slow_;
    updateMax(serialMax_, serialUs);
    updateMax(uiMax_, uiUs);
    updateMax(lvglMax_, lvglUs);
    updateMax(flushMax_, flushMaxUs);
    uiSum_ += uiUs;
    lvglSum_ += lvglUs;
    flushSum_ += flushUs;
    flushes_ += flushes;
  }

  // At most once per period: true with a one-line summary in `out` if the window had a slow
  // pass (or always, in every-window mode). The window restarts either way.
  bool report(uint32_t nowMs, char* out, size_t outLen) {
    if (!started_) {
      started_ = true;
      startMs_ = nowMs;
      return false;
    }
    const uint32_t elapsed = nowMs - startMs_;
    if (elapsed < periodMs_) return false;
    const bool want = passes_ > 0 && (everyWindow_ || slow_ > 0);
    if (want) {
      snprintf(out, outLen,
               "[ui-timing] %lums %lu passes, %lu >%luus | max us: serial %lu ui %lu lvgl %lu flush %lu | "
               "avg us: ui %lu lvgl %lu | flushes %lu, %luus each",
               ul(elapsed), ul(passes_), ul(slow_), ul(slowUs_), ul(serialMax_), ul(uiMax_), ul(lvglMax_),
               ul(flushMax_), ul(uiSum_ / passes_), ul(lvglSum_ / passes_), ul(flushes_),
               ul(flushes_ ? flushSum_ / flushes_ : 0));
    }
    *this = Window(periodMs_, slowUs_, everyWindow_);
    started_ = true;
    startMs_ = nowMs;
    return want;
  }

 private:
  static void updateMax(uint32_t& m, uint32_t v) {
    if (v > m) m = v;
  }
  static unsigned long ul(uint64_t v) { return static_cast<unsigned long>(v); }

  uint32_t periodMs_, slowUs_;
  bool     everyWindow_;
  bool     started_ = false;
  uint32_t startMs_ = 0;
  uint32_t passes_ = 0, slow_ = 0, flushes_ = 0;
  uint32_t serialMax_ = 0, uiMax_ = 0, lvglMax_ = 0, flushMax_ = 0;
  uint64_t uiSum_ = 0, lvglSum_ = 0, flushSum_ = 0;
};
}  // namespace UiTiming
