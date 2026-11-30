// Settings (Figma "Settings — Overview"): scanner, Wi-Fi, Sheets and Low Power Mode rows,
// each with its button, and the telemetry panel (battery first). Refreshed once a second
// while showing. The design had three 92 px rows; four 80 px rows fit the same card.
#include "Cloud.h"
#include "Config.h"
#include "Device.h"
#include "Network.h"
#include "Scanner.h"
#include "Screens.h"
#include "Theme.h"
#include <stdio.h>

using namespace Theme;

namespace SettingsScreen {
namespace {
constexpr int32_t X = CARD_X, Y = CARD_Y;

struct Row {
  lv_obj_t* title;
  lv_obj_t* sub;
};
Row       g_rows[4];
lv_obj_t* g_lowPowerOn  = nullptr;          // "Turn On" (outline) and "Turn Off" (red) share a spot
lv_obj_t* g_lowPowerOff = nullptr;

enum Metric { BATTERY, STATUS, HEALTH, TIME_LEFT, LIFETIME, RAM, PSRAM, UPTIME, TEMP, METRICS };
lv_obj_t* g_metric[METRICS] = {};

void onBluetooth(lv_event_t*) { Nav::go(ScreenId::Bluetooth); }
void onWifi(lv_event_t*) { Nav::go(ScreenId::Wifi); }
void onSync(lv_event_t*) {
  Cloud::requestSync();
  Chrome::toast("Syncing with the Sheet");
}
void onLowPower(lv_event_t* e) {
  Power::setLowPower(lv_event_get_user_data(e) != nullptr);
  tick();
}

lv_obj_t* g_rowBox[4] = {};

Row row(lv_obj_t* scr, int i, Btn kind, const char* label, lv_event_cb_t cb, void* user = nullptr) {
  // Figma rows were 692x92 r18 at card (28, 84 + 104 i), button 252x48 at +418,+22.
  // Four rows: 80 tall every 88 px from 72, button centred the same way.
  lv_obj_t* r = rect(scr, X + 28, Y + 72 + 88 * i, 692, 80, ROW, 18);
  g_rowBox[i] = r;
  Row out;
  out.title = text(r, "", F_MED_24, INK, 22, 9, 380);
  out.sub   = text(r, "", F_REG_16, MUTED, 22, 44, 380, LV_LABEL_LONG_MODE_CLIP);
  if (label) button(r, kind, label, 418, 16, 252, 48, F_REG_22, cb, user);
  return out;
}

lv_obj_t* metric(lv_obj_t* panel, int i, const char* label) {   // label left, value right, one line each
  const int32_t y = 58 + 32 * i;
  text(panel, label, F_REG_18, MUTED, 24, y);
  lv_obj_t* v = text(panel, "", F_MED_18, INK, 24, y, 312, LV_LABEL_LONG_MODE_CLIP);
  lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
  return v;
}
}  // namespace

void build(lv_obj_t* scr) {
  text(scr, "Settings", F_MED_32, INK, X + 28, Y + 22);
  g_rows[0] = row(scr, 0, Btn::Outline, "Bluetooth Options", onBluetooth);
  g_rows[1] = row(scr, 1, Btn::Outline, "WiFi Options", onWifi);
  g_rows[2] = row(scr, 2, Btn::Primary, "Force Sync", onSync);
  g_rows[3] = row(scr, 3, Btn::Outline, nullptr, nullptr);
  g_lowPowerOn  = button(g_rowBox[3], Btn::Outline, "Turn On", 418, 16, 252, 48, F_REG_22, onLowPower, g_rowBox[3]);
  g_lowPowerOff = button(g_rowBox[3], Btn::Primary, "Turn Off", 418, 16, 252, 48, F_REG_22, onLowPower, nullptr);

  // "Telemetry" panel (Figma: 360x376 at card 748,28), a little taller for the battery rows
  lv_obj_t* t = rect(scr, X + 748, Y + 20, 360, 392, ROW_SOFT, 20);
  text(t, "Telemetry:", F_MED_26, INK, 24, 14);
  const char* labels[METRICS] = {"Battery", "Status", "Health", "Time left", "Lifetime",
                                 "RAM", "PSRAM", "Uptime", "CPU Temp"};
  for (int i = 0; i < METRICS; ++i) g_metric[i] = metric(t, i, labels[i]);
  text(t, BESS_VERSION, F_REG_13, MUTED, 24, 360);
}

void tick() {
  char buf[96];
  const ScannerStatus s = Scanner::status();
  setTextIfChanged(g_rows[0].title, s.hasSavedDevice || s.state == ScannerState::Connected ? s.name.c_str() : "No scanner");
  const char* scanner = "";
  switch (s.state) {
    case ScannerState::Connected:   scanner = "Connected"; break;
    case ScannerState::Connecting:  scanner = "Connecting..."; break;
    case ScannerState::Discovering: scanner = "Searching for scanners..."; break;
    case ScannerState::Idle:        scanner = s.hasSavedDevice ? "Waiting for it to wake up" : "Add one in Bluetooth Options"; break;
  }
  setTextIfChanged(g_rows[0].sub, scanner);

  const NetworkStatus n = Network::status();
  switch (n.state) {
    case NetworkState::Connected:  snprintf(buf, sizeof(buf), "Online (%d dBm)", n.rssi); break;
    case NetworkState::Connecting: snprintf(buf, sizeof(buf), "Connecting..."); break;
    case NetworkState::Offline:    snprintf(buf, sizeof(buf), "Offline"); break;
  }
  setTextIfChanged(g_rows[1].title, buf);
  setTextIfChanged(g_rows[1].sub, n.ssid.empty() ? "No network set" : n.ssid.c_str());

  const CloudStatus c = Cloud::status();
  if (c.link == CloudLink::NotSetUp)    snprintf(buf, sizeof(buf), "Sheets not set up");
  else if (!c.wifiConnected)            snprintf(buf, sizeof(buf), "Offline");
  else if (c.link == CloudLink::Ok)     snprintf(buf, sizeof(buf), "Connected");
  else if (c.link == CloudLink::NetError || c.link == CloudLink::ServerError)
    snprintf(buf, sizeof(buf), "Sheets: %s (HTTP %d)", Cloud::linkText(c.link), c.lastHttpCode);
  else                                  snprintf(buf, sizeof(buf), "Sheets: %s", Cloud::linkText(c.link));
  setTextIfChanged(g_rows[2].title, buf);
  const std::string synced = c.lastSyncAgoSec == UINT32_MAX ? "never" : formatDuration(c.lastSyncAgoSec) + " ago";
  snprintf(buf, sizeof(buf), "Synced: %s   Waiting: %lu%s", synced.c_str(), (unsigned long)c.pendingEvents,
           c.photosWaiting ? ("   Photos: " + std::to_string(c.photosWaiting)).c_str() : "");
  setTextIfChanged(g_rows[2].sub, buf);

  // Low Power Mode
  const bool lowPower = Power::lowPower();
  setTextIfChanged(g_rows[3].title, lowPower ? "Low Power Mode: On" : "Low Power Mode: Off");
  if (!lowPower) snprintf(buf, sizeof(buf), "Turns on by itself at %d%% battery", LOW_POWER_AUTO_PERCENT);
  else if (Power::lowPowerAutomatic()) snprintf(buf, sizeof(buf), "On: battery low. Off again at %d%%", LOW_POWER_AUTO_OFF_PERCENT);
  else snprintf(buf, sizeof(buf), "Dimmer screen, Wi-Fi naps, syncs every %lu min",
                (unsigned long)(LOW_POWER_SYNC_MS / 60000));
  setTextIfChanged(g_rows[3].sub, buf);
  setVisible(g_lowPowerOn, !lowPower);
  setVisible(g_lowPowerOff, lowPower);

  // Telemetry: battery first
  const BatteryStatus b = Power::battery();
  const bool known = b.percent >= 0;
  if (known) snprintf(buf, sizeof(buf), "%d%%   %.2f V", b.percent, b.volts);
  else snprintf(buf, sizeof(buf), b.state == ChargeState::NoBattery ? "None" : "Measuring");
  setTextIfChanged(g_metric[BATTERY], buf);
  setTextIfChanged(g_metric[STATUS], Power::stateText(b.state));
  snprintf(buf, sizeof(buf), "%d%%   %.1f cycles", b.healthPercent, b.cycles);
  setTextIfChanged(g_metric[HEALTH], buf);
  if (b.minutesLeft != UINT32_MAX) snprintf(buf, sizeof(buf), "about %s", formatDuration(b.minutesLeft * 60).c_str());
  else snprintf(buf, sizeof(buf), "%s", b.state == ChargeState::Charging ? "Charging" : "-");
  setTextIfChanged(g_metric[TIME_LEFT], buf);
  snprintf(buf, sizeof(buf), "%lu h on battery", (unsigned long)b.hoursOnBattery);
  setTextIfChanged(g_metric[LIFETIME], buf);

  const SystemMetrics m = Telemetry::read();
  snprintf(buf, sizeof(buf), "%lu KB free / %lu KB", (unsigned long)(m.heapFree / 1024), (unsigned long)(m.heapTotal / 1024));
  setTextIfChanged(g_metric[RAM], buf);
  snprintf(buf, sizeof(buf), "%.1f MB free / %lu MB", m.psramFree / 1048576.0, (unsigned long)(m.psramTotal / 1048576));
  setTextIfChanged(g_metric[PSRAM], buf);
  setTextIfChanged(g_metric[UPTIME], formatDuration(m.uptimeSec).c_str());
  snprintf(buf, sizeof(buf), "%.1f F", m.chipTempC * 9.0f / 5.0f + 32.0f);
  setTextIfChanged(g_metric[TEMP], buf);
}
}  // namespace SettingsScreen
