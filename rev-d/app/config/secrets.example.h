#pragma once
// Copy this file to secrets.local.h (git ignores it) and fill it in.
// SCRIPT_URL: the STATION script's /exec URL (apps-script/station/Code.gs, deployed as
// "Anyone"). API_TOKEN must match TOKEN in Code.gs.

#define WIFI_SSID    "Guest"     // default network until one is picked in Settings (2.4 GHz)
#define WIFI_PASS    ""
#define SCRIPT_URL   ""          // empty: Cloud stays off and Settings says "not set up"
#define API_TOKEN    ""
// Microsoft backend instead (power-platform/WEB-HOSTING.md). Set both to switch over: the
// signed URL of the "Station Device" flow and the device token it checks. This station's ID
// (Settings telemetry, or the "device" column in Metrics) must be on the flow's allowlist.
// #define POWER_AUTOMATE_URL          "https://...logic.azure.com/workflows/.../invoke?..."
// #define POWER_AUTOMATE_DEVICE_TOKEN ""
#define SETTINGS_PIN "000000"    // 6 digits, asked every time Settings opens
