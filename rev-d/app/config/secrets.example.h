#pragma once
// Copy this file to secrets.local.h (git ignores it) and fill it in.
// SCRIPT_URL: the STATION script's /exec URL (apps-script/station/Code.gs, deployed as
// "Anyone"). API_TOKEN must match TOKEN in Code.gs.

#define WIFI_SSID    "Guest"     // default network until one is picked in Settings (2.4 GHz)
#define WIFI_PASS    ""
#define SCRIPT_URL   ""          // empty: Cloud stays off and Settings says "not set up"
#define API_TOKEN    ""
#define SETTINGS_PIN "000000"    // 6 digits, asked every time Settings opens
