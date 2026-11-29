#pragma once
// ============================================================================
//  Settings you might want to change. Secrets (Wi-Fi password, script URL, API
//  token, settings PIN) live in secrets.local.h, which git ignores: copy
//  secrets.example.h to secrets.local.h and fill it in.
// ============================================================================
#include <stdint.h>

#if __has_include("secrets.local.h")
#include "secrets.local.h"
#else
#include "secrets.example.h"
#endif

#define BESS_VERSION "v2026.2"

// ---- Timing -----------------------------------------------------------------------
constexpr uint32_t SYNC_INTERVAL_MS      = 5 * 60 * 1000;  // pull roster + items from Sheets
constexpr uint32_t METRICS_INTERVAL_MS   = 60 * 1000;      // push chip health to Sheets
constexpr uint32_t UPLOAD_RETRY_MS       = 5 * 1000;
constexpr uint32_t CONFIG_ERROR_RETRY_MS = 60 * 1000;      // setup problems (wrong token, not public)
constexpr uint32_t WIFI_RETRY_MS         = 10 * 1000;
constexpr uint32_t WIFI_JOIN_TIMEOUT_MS  = 15 * 1000;
constexpr uint32_t SCANNER_RETRY_MS      = 10 * 1000;
constexpr uint32_t DISCOVERY_DURATION_MS = 5 * 1000;
constexpr uint32_t SESSION_IDLE_MS       = 3 * 60 * 1000;  // sign out after this long with no touch or scan
constexpr uint32_t SCREEN_DIM_MS         = 60 * 1000;      // dim the backlight after this long idle
constexpr int      BACKLIGHT_DIM_PERCENT = 25;
constexpr uint32_t LOADING_MIN_MS        = 1200;           // the loading screen shows at least this long (Figma)
constexpr uint32_t PHOTOS_PER_SYNC       = 8;              // photo downloads per pass, so events never wait long

// ---- Battery (BAT_ADC on GPIO20 through the board's divider; see docs/hardware.md) ---
// Calibrate BATTERY_DIVIDER against a meter: it's (battery volts) / (volts at the pin).
constexpr float BATTERY_DIVIDER = 2.0f;
