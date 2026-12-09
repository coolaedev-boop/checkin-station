#pragma once
// ============================================================================
//  Ui: builds the v2026.2 screens and moves between them. Reads the other modules
//  through their APIs only. Call begin() on the LVGL task (or with its lock held);
//  everything after that runs from LVGL timers on that task.
// ============================================================================

namespace Ui {
void begin();      // loading screen first; the app screens are built while it animates
}
