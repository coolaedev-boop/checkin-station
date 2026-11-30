// Wi-Fi on the ESP32-C6 (esp_wifi_remote over ESP-Hosted: the normal esp_wifi API).
// Ported from the S3 station's Network.cpp: same states, same "only save a network once
// it actually connects" rule, same retry timing.
#include "Device.h"
#include "Network.h"
#include "Config.h"
#include "Platform.h"
#include "Prefs.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <algorithm>
#include <atomic>
#include <ctype.h>
#include <deque>
#include <mutex>
#include <string.h>

namespace {
constexpr char     TAG[] = "wifi";
constexpr size_t   MAX_NETWORKS   = 20;
constexpr uint8_t  TRIES_PER_JOIN = 2;

struct Credentials {
  std::string ssid, password;
};
enum class CmdType : uint8_t { Scan, Join, Forget };
struct Command {
  CmdType     type;
  Credentials creds;
};

// ---- Shared (g_mutex) -------------------------------------------------------------
std::mutex               g_mutex;
std::deque<Command>      g_commands;
std::vector<WifiNetwork> g_networks;
NetworkStatus            g_status{NetworkState::Offline, "", 0, false, false, JoinResult::None, ""};
std::atomic<uint32_t>    g_networksRev{0};
// Driver events (event task) -> Wi-Fi task
std::atomic<uint8_t>     g_lastReason{0};
std::atomic<bool>        g_gotIp{false};
std::atomic<bool>        g_linkUp{false};
std::atomic<bool>        g_scanDone{false};

// ---- Wi-Fi task only ----------------------------------------------------------------
Prefs        g_prefs;
Credentials  g_active, g_current;
bool         g_hasSaved = false;
NetworkState g_state = NetworkState::Offline;
std::string  g_stateSsid;
JoinResult   g_join = JoinResult::None;
std::string  g_joinSsid;

struct Attempt {
  bool        running = false, trial = false;
  uint8_t     tries = 0;
  Credentials creds;
  uint32_t    startedMs = 0;
};
Attempt     g_attempt;
bool        g_scanning = false, g_scanPending = false, g_joinPending = false, g_pendingIsTrial = false;
Credentials g_pendingJoin;
uint32_t    g_lastAttemptEndMs = 0;

bool credentialsValid(const Credentials& c) {
  if (c.ssid.empty() || c.ssid.size() > 32) return false;
  const size_t n = c.password.size();
  if (n == 0 || (n >= 8 && n <= 63)) return true;
  return n == 64 && std::all_of(c.password.begin(), c.password.end(), [](char ch) { return isxdigit((unsigned char)ch) != 0; });
}

void publish() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_status.state    = g_state;
  g_status.ssid     = g_stateSsid;
  g_status.scanning = g_scanning || g_scanPending;
  g_status.hasSaved = g_hasSaved;
  g_status.join     = g_join;
  g_status.joinSsid = g_joinSsid;
}

void onEvent(void*, esp_event_base_t base, int32_t id, void* data) {
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    g_gotIp = true;
    g_linkUp = true;
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    g_linkUp = false;
    const uint8_t reason = static_cast<wifi_event_sta_disconnected_t*>(data)->reason;
    if (reason != WIFI_REASON_ASSOC_LEAVE) g_lastReason = reason ? reason : uint8_t(WIFI_REASON_UNSPECIFIED);
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) {
    g_scanDone = true;
  }
}

WifiSecurity securityOf(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN:         return WifiSecurity::Open;
    case WIFI_AUTH_WEP:
    case WIFI_AUTH_WPA_PSK:      return WifiSecurity::Legacy;
    case WIFI_AUTH_ENTERPRISE:
    case WIFI_AUTH_WPA3_ENT_192: return WifiSecurity::Enterprise;
    default:                     return WifiSecurity::Password;
  }
}

JoinResult resultFor(uint8_t reason, bool hasPassword) {
  switch (reason) {
    case WIFI_REASON_NO_AP_FOUND: return JoinResult::NotFound;
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE: return hasPassword ? JoinResult::WrongPassword : JoinResult::Failed;
    default:                      return JoinResult::Failed;
  }
}

void startAttempt(const Credentials& creds, bool trial, uint8_t tries) {
  esp_wifi_disconnect();
  vTaskDelay(pdMS_TO_TICKS(150));                 // let that hang-up's event go by
  g_lastReason = 0;
  g_gotIp      = false;
  g_attempt    = {true, trial, tries, creds, Platform::millis()};
  g_state      = NetworkState::Connecting;
  g_stateSsid  = creds.ssid;
  publish();
  ESP_LOGI(TAG, "connecting to %s", creds.ssid.c_str());
  if (!credentialsValid(creds)) {
    g_lastReason = WIFI_REASON_UNSPECIFIED;
    return;
  }
  wifi_config_t cfg{};
  // A 32-byte SSID / 64-char password fills the field with no terminator, which the driver allows
  memcpy(cfg.sta.ssid, creds.ssid.data(), std::min(creds.ssid.size(), sizeof(cfg.sta.ssid)));
  memcpy(cfg.sta.password, creds.password.data(), std::min(creds.password.size(), sizeof(cfg.sta.password)));
  cfg.sta.threshold.authmode = creds.password.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;
  cfg.sta.scan_method        = WIFI_ALL_CHANNEL_SCAN;
  cfg.sta.sort_method        = WIFI_CONNECT_AP_BY_SIGNAL;
  esp_wifi_set_config(WIFI_IF_STA, &cfg);
  esp_wifi_connect();
}

void attemptSucceeded() {
  if (g_attempt.trial) {
    g_active   = g_attempt.creds;
    g_hasSaved = true;
    g_prefs.putString("ssid", g_active.ssid);
    g_prefs.putString("pass", g_active.password);
    g_join     = JoinResult::Joined;
    g_joinSsid = g_active.ssid;
  }
  g_attempt.running = false;
  g_current   = g_attempt.creds;
  g_state     = NetworkState::Connected;
  g_stateSsid = g_attempt.creds.ssid;
  publish();
  ESP_LOGI(TAG, "connected to %s", g_stateSsid.c_str());
}

void attemptFailed(JoinResult why, uint8_t reason) {
  const Attempt failed = g_attempt;
  g_attempt.running  = false;
  g_lastAttemptEndMs = Platform::millis();
  esp_wifi_disconnect();
  ESP_LOGW(TAG, "couldn't connect to %s (reason %u)", failed.creds.ssid.c_str(), unsigned(reason));
  if (failed.tries + 1 < TRIES_PER_JOIN) {
    startAttempt(failed.creds, failed.trial, failed.tries + 1);
    return;
  }
  if (failed.trial) {
    g_join     = why;
    g_joinSsid = failed.creds.ssid;
    if (!g_active.ssid.empty()) {                 // back to the network that was working
      startAttempt(g_active, false, 0);
      return;
    }
  }
  g_state     = NetworkState::Offline;
  g_stateSsid = g_active.ssid;
  publish();
}

void driveAttempt() {
  if (!g_attempt.running) return;
  if (g_gotIp && g_linkUp) attemptSucceeded();
  else if (const uint8_t reason = g_lastReason.exchange(0)) attemptFailed(resultFor(reason, !g_attempt.creds.password.empty()), reason);
  else if (Platform::millis() - g_attempt.startedMs >= WIFI_JOIN_TIMEOUT_MS) attemptFailed(JoinResult::Failed, 0);
}

void keepAlive() {
  if (g_attempt.running || g_scanning || g_joinPending) return;
  if (g_state == NetworkState::Connected && !g_linkUp) {
    g_state            = NetworkState::Offline;
    g_lastAttemptEndMs = Platform::millis();
    publish();
    ESP_LOGW(TAG, "lost %s", g_stateSsid.c_str());
  }
  if (g_state == NetworkState::Offline && !g_active.ssid.empty() && Platform::millis() - g_lastAttemptEndMs >= WIFI_RETRY_MS)
    startAttempt(g_active, false, 0);
}

void startScanIfIdle() {
  if (!g_scanPending || g_attempt.running || g_joinPending) return;
  wifi_scan_config_t sc{};
  sc.show_hidden          = false;
  sc.scan_type            = WIFI_SCAN_TYPE_ACTIVE;
  sc.scan_time.active.max = 300;
  g_scanDone = false;
  g_scanPending = false;
  g_scanning = esp_wifi_scan_start(&sc, false) == ESP_OK;
  publish();
}

void pollScan() {
  if (!g_scanning || !g_scanDone) return;
  g_scanning = false;
  uint16_t count = 0;
  esp_wifi_scan_get_ap_num(&count);
  std::vector<wifi_ap_record_t> recs(count);
  if (count) esp_wifi_scan_get_ap_records(&count, recs.data());
  std::vector<WifiNetwork> list;
  for (uint16_t i = 0; i < count; ++i) {
    const std::string ssid(reinterpret_cast<const char*>(recs[i].ssid));
    if (ssid.empty()) continue;
    const WifiNetwork net{ssid, recs[i].rssi, securityOf(recs[i].authmode)};
    auto same = std::find_if(list.begin(), list.end(), [&](const WifiNetwork& n) { return n.ssid == net.ssid; });
    if (same == list.end())          list.push_back(net);
    else if (net.rssi > same->rssi)  *same = net;
  }
  std::sort(list.begin(), list.end(), [](const WifiNetwork& a, const WifiNetwork& b) { return a.rssi > b.rssi; });
  if (list.size() > MAX_NETWORKS) list.resize(MAX_NETWORKS);
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_networks = std::move(list);
  }
  ++g_networksRev;
  publish();
}

bool popCommand(Command& out) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_commands.empty()) return false;
  out = std::move(g_commands.front());
  g_commands.pop_front();
  return true;
}

void handleCommands() {
  Command cmd;
  while (popCommand(cmd)) {
    switch (cmd.type) {
      case CmdType::Scan: g_scanPending = true; break;
      case CmdType::Join:
        g_pendingJoin    = std::move(cmd.creds);
        g_pendingIsTrial = true;
        g_joinPending    = true;
        g_join           = JoinResult::Joining;
        g_joinSsid       = g_pendingJoin.ssid;
        break;
      case CmdType::Forget:
        g_prefs.remove("ssid");
        g_prefs.remove("pass");
        g_hasSaved = false;
        g_active   = {WIFI_SSID, WIFI_PASS};
        g_join     = JoinResult::None;
        g_joinSsid.clear();
        g_joinPending = false;
        if (g_active.ssid.empty()) {
          g_attempt.running = false;
          esp_wifi_disconnect();
          g_state = NetworkState::Offline;
          g_stateSsid.clear();
        } else if (!(g_linkUp && g_current.ssid == g_active.ssid && g_current.password == g_active.password)) {
          g_pendingJoin    = g_active;
          g_pendingIsTrial = false;
          g_joinPending    = true;
        }
        break;
    }
    publish();
  }
  if (g_joinPending && !g_scanning) {
    g_joinPending = false;
    startAttempt(g_pendingJoin, g_pendingIsTrial, 0);
  }
}

// Signal strength is a remote call to the C6, so it's read here every 2 s, never by the UI.
void refreshRssi() {
  int8_t rssi = 0;
  wifi_ap_record_t ap{};
  if (g_state == NetworkState::Connected && g_linkUp && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) rssi = ap.rssi;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_status.rssi = rssi;
}

// Low Power Mode: the C6's radio sleeps between beacons it must hear (max modem sleep)
// instead of after every one. Adds some latency to each request, saves most radio power.
void applyPowerSave() {
  static int applied = -1;
  const int want = Power::lowPower() ? 1 : 0;
  if (want == applied) return;
  const esp_err_t err = esp_wifi_set_ps(want ? WIFI_PS_MAX_MODEM : WIFI_PS_MIN_MODEM);
  if (err == ESP_OK) {
    applied = want;
    ESP_LOGI(TAG, "radio power save: %s", want ? "max" : "normal");
  } else if (applied == -1) {
    applied = -2;                                  // log once, keep trying quietly
    ESP_LOGW(TAG, "esp_wifi_set_ps failed: %s", esp_err_to_name(err));
  }
}

void wifiTask(void*) {
  if (!g_active.ssid.empty()) startAttempt(g_active, false, 0);
  for (uint32_t pass = 0;; ++pass) {
    if (pass % 10 == 0) applyPowerSave();
    handleCommands();
    driveAttempt();
    startScanIfIdle();
    pollScan();
    keepAlive();
    if (pass % 20 == 0) refreshRssi();
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}
}  // namespace

void Network::begin() {
  g_prefs.begin("network");
  if (g_prefs.isKey("ssid")) {
    g_active   = {g_prefs.getString("ssid"), g_prefs.getString("pass")};
    g_hasSaved = !g_active.ssid.empty();
  }
  if (!g_hasSaved) g_active = {WIFI_SSID, WIFI_PASS};
  g_stateSsid = g_active.ssid;

  ESP_ERROR_CHECK(esp_netif_init());
  esp_err_t err = esp_event_loop_create_default();
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) ESP_ERROR_CHECK(err);
  esp_netif_create_default_wifi_sta();
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  if (esp_wifi_init(&cfg) != ESP_OK) {            // the C6 didn't answer over SDIO
    ESP_LOGE(TAG, "Wi-Fi radio (ESP32-C6) not responding");
    publish();
    return;
  }
  esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onEvent, nullptr);
  esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, onEvent, nullptr);
  esp_wifi_set_storage(WIFI_STORAGE_RAM);         // credentials live in our own NVS slot
  esp_wifi_set_mode(WIFI_MODE_STA);
  esp_wifi_start();
  publish();
  xTaskCreatePinnedToCore(wifiTask, "wifi", 6144, nullptr, 3, nullptr, 0);
}

void Network::scan() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_commands.push_back({CmdType::Scan, {}});
  g_status.scanning = true;
}

std::vector<WifiNetwork> Network::networks() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_networks;
}

uint32_t Network::networksRevision() { return g_networksRev.load(); }

void Network::join(const std::string& ssid, const std::string& password) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_commands.push_back({CmdType::Join, {ssid, password}});
  g_status.join     = JoinResult::Joining;
  g_status.joinSsid = ssid;
}

void Network::forget() {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_commands.push_back({CmdType::Forget, {}});
}

bool Network::connected() { return g_linkUp.load(); }

NetworkStatus Network::status() {
  NetworkStatus s;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    s = g_status;
  }
  if (s.state != NetworkState::Connected) s.rssi = 0;
  return s;
}
