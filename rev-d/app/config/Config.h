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

// Backend. With POWER_AUTOMATE_URL set (secrets.local.h), the station talks to the Microsoft
// version (power-platform/: the "Station Device" flow in front of the Excel workbook); without
// it, to Google Apps Script at SCRIPT_URL.
#ifndef POWER_AUTOMATE_URL
#define POWER_AUTOMATE_URL ""
#endif
#ifndef POWER_AUTOMATE_DEVICE_TOKEN
#define POWER_AUTOMATE_DEVICE_TOKEN ""
#endif
constexpr bool USE_POWER_AUTOMATE = sizeof(POWER_AUTOMATE_URL) > 1;

#define BESS_VERSION "v2026.2"

// ---- Timing -----------------------------------------------------------------------
constexpr uint32_t SYNC_INTERVAL_MS      = 5 * 60 * 1000;  // pull roster + items from Sheets
// Every Excel call costs one of Microsoft's 1,600 "Run script" calls a day (shared with the
// dashboard and other stations) and takes 15-35 s, so the Microsoft backend gets fewer.
constexpr uint32_t SNAPSHOT_HOLD_AFTER_UPLOAD_MS = 45000;
constexpr uint32_t METRICS_INTERVAL_MS   = USE_POWER_AUTOMATE ? 5 * 60 * 1000 : 60 * 1000;   // push chip health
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
constexpr uint32_t PHOTOS_PER_SYNC       = USE_POWER_AUTOMATE ? 1 : 8;   // photo downloads per pass, so events never wait long

// ---- Battery (BAT_ADC on GPIO20 through the board's divider; see docs/hardware.md) ---
// The schematic's divider is R12 200K over R15 100K (both 1%): the pin sees a third of the
// cell. BATTERY_DIVIDER is (battery volts) / (volts at the pin); fine-tune against a meter.
constexpr float    BATTERY_DIVIDER          = 3.0f;
constexpr uint32_t BATTERY_MAH              = 3000;   // the pack's rated capacity (ETWOWUP 103665)
constexpr uint32_t BATTERY_CHARGE_MA        = 1000;   // first guess at the charger's current, until learned
constexpr uint32_t BATTERY_RATED_CYCLES     = 500;    // cycles to 80% capacity (typical LiPo rating)
constexpr uint32_t BATTERY_DRAW_MW          = 2000;   // first guess at the draw, until time left is learned
constexpr uint32_t LOW_POWER_DRAW_MW        = 900;
constexpr float    BATTERY_IR_OHMS          = 0.15f;  // pack + wiring resistance: reading under load is this x current low
constexpr int      LOW_BATTERY_PERCENT      = 10;     // warn on screen at and below this
// Too low to start (measured at power-on, before the screen and radios load it): the
// battery screen shows and the board sleeps, checking for a charger, until it's back above
// START_RESUME_VOLTS (or a charger is plugged in: USB then powers everything).
constexpr float    START_MIN_VOLTS          = 3.30f;  // 0% resting
constexpr float    START_RESUME_VOLTS       = 3.45f;  // 5% resting
constexpr uint32_t DEAD_SHOW_MS             = 4000;   // how long the empty battery shows
// Running: 0% is START_MIN_VOLTS resting. At 0% on battery (or a reading under load below
// EMPTY_FLOOR_VOLTS) it saves everything, shows the empty battery and goes to the sleep
// above, instead of browning out in the middle of a flash write.
constexpr float    EMPTY_FLOOR_VOLTS        = 3.15f;
constexpr uint32_t DEAD_RECHECK_S           = 30;     // asleep: look for a charger this often

// ---- Optional parts ---------------------------------------------------------------------
// Everything works without the vibration motor (DRV2605L + LRA) and the motion sensor: each
// is looked for once at boot and quietly skipped if it isn't there. Set false to not even
// look (for a build that will never have one).
constexpr bool USE_HAPTICS       = true;
constexpr bool USE_MOTION_SENSOR = true;
constexpr bool USE_CAMERA        = true;   // the OV5647 on the CAMERA (MIPI-CSI) connector

// ---- Camera barcode scanning -------------------------------------------------------------
// CAMERA_ROTATION: how far (clockwise) the camera's picture must turn to look upright on the
// bare panel in its native portrait position. Waveshare's example flips it both ways (180).
// If the preview is sideways or upside down, change this by 90 or 180.
constexpr int      CAMERA_ROTATION  = 180;
constexpr uint32_t CAMERA_SCAN_WINDOW_MS = 2000;   // after pressing Scan, keep looking this long

// ---- Motion sensor (auto-rotate) -------------------------------------------------------
// How the sensor is mounted: which of its axes points along the panel's +x, +y and +z.
// Panel axes: hold the bare panel in its native portrait position (glass toward you):
// +x is right, +y down, +z out of the glass. 1 = sensor X, 2 = Y, 3 = Z, negative = the
// opposite way. Check after fitting it: the boot log prints "motion: down ..." with the
// device standing in landscape; x should be about +1 (the panel's right side is down there).
constexpr int8_t   IMU_PANEL_X = 1, IMU_PANEL_Y = -2, IMU_PANEL_Z = 3;
constexpr uint32_t MOTION_POLL_MS           = 100;
constexpr uint32_t MOTION_POLL_LOW_POWER_MS = 250;

// ---- Low Power Mode ------------------------------------------------------------------
constexpr int      LOW_POWER_AUTO_PERCENT     = 20;   // turns on by itself at this charge, on battery
constexpr int      LOW_POWER_AUTO_OFF_PERCENT = 80;   // ...and off once charging gets back here
constexpr int      LOW_POWER_BACKLIGHT        = 45;   // percent, while in use
constexpr int      LOW_POWER_DIM_PERCENT      = 10;
constexpr uint32_t LOW_POWER_DIM_MS           = 15 * 1000;
constexpr uint32_t LOW_POWER_SCREEN_OFF_MS    = 45 * 1000;    // backlight off; a tap or scan wakes it
constexpr uint32_t LOW_POWER_FRAME_MS         = 33;           // 30 fps instead of 60
constexpr uint32_t LOW_POWER_SYNC_MS          = 15 * 60 * 1000;
constexpr uint32_t LOW_POWER_METRICS_MS       = 10 * 60 * 1000;
