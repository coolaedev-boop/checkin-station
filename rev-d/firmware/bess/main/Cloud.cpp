// The station's backend: Google Apps Script (apps-script/station/Code.gs), or the Microsoft
// version (power-platform/: the "Station Device" Power Automate flow in front of the Excel
// workbook) when POWER_AUTOMATE_URL is set. Ported from the S3 station's Cloud.cpp: same queue
// rules, same reply classification, same requests on Microsoft (every call is a JSON POST with
// the token and this station's ID). New here: Create Project uploads, and item photo downloads
// after each sync (only photos whose hash changed).
#include "Cloud.h"
#include "Config.h"
#include "Camera.h"
#include "Device.h"
#include "Rotation.h"
#include "Inventory.h"
#include "Network.h"
#include "Photos.h"
#include "Platform.h"
#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/base64.h"
#include <algorithm>
#include <atomic>
#include <deque>
#include <math.h>
#include <mutex>
#include <set>
#include <stdio.h>
#include <time.h>

namespace {
constexpr char     TAG[] = "cloud";
constexpr size_t   MAX_PENDING = 200;
// An Excel call takes 15-35 s and can queue behind the dashboard's; the flow gives up at 120 s.
constexpr int      HTTP_TIMEOUT_MS = USE_POWER_AUTOMATE ? 110000 : 15000;
constexpr uint32_t SYNC_FAIL_RETRY_MS = 30000;
constexpr uint32_t PHOTO_PASS_MS = 2000;                 // between photo catch-up passes
constexpr uint32_t METRICS_BUSY_INTERVAL_MS = 5 * 60 * 1000;
constexpr size_t   MAX_BODY = 4 * 1024 * 1024;           // a snapshot or one base64 photo

std::mutex              g_mutex;
std::deque<std::string> g_pending;                       // JSON bodies waiting to upload
CloudStatus             g_status{false, 0, 0, CloudLink::Unknown, 0, UINT32_MAX, 0};
uint32_t                g_lastSyncMs = 0;
bool                    g_everSynced = false;
std::atomic<bool>       g_syncRequested{true};
std::atomic<uint32_t>   g_eventSeq{0};
std::atomic<uint32_t>   g_photosWaiting{0};

// ---- HTTP ---------------------------------------------------------------------------
struct HopResult {
  int         code = 0;                                  // <0: network error
  std::string location;
  bool        json = false;
  std::string body;
};

esp_err_t onHttp(esp_http_client_event_t* e) {
  auto* r = static_cast<HopResult*>(e->user_data);
  if (e->event_id == HTTP_EVENT_ON_HEADER) {
    if (strcasecmp(e->header_key, "Location") == 0) r->location = e->header_value;
    if (strcasecmp(e->header_key, "Content-Type") == 0) r->json = strncmp(e->header_value, "application/json", 16) == 0;
  } else if (e->event_id == HTTP_EVENT_ON_DATA && r->json && r->body.size() + e->data_len <= MAX_BODY) {
    r->body.append(static_cast<const char*>(e->data), e->data_len);   // HTML pages are never kept
  }
  return ESP_OK;
}

HopResult hop(const char* method, const std::string& url, const std::string& body) {
  HopResult r;
  esp_http_client_config_t cfg{};
  cfg.url                   = url.c_str();
  cfg.method                = strcmp(method, "POST") == 0 ? HTTP_METHOD_POST : HTTP_METHOD_GET;
  cfg.timeout_ms            = HTTP_TIMEOUT_MS;
  cfg.disable_auto_redirect = true;                       // the first hop is judged by hand (see callScript)
  cfg.crt_bundle_attach     = esp_crt_bundle_attach;
  cfg.event_handler         = onHttp;
  cfg.user_data             = &r;
  cfg.buffer_size           = 4096;
  cfg.buffer_size_tx        = 2048;
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c) {
    r.code = -1;
    return r;
  }
  if (cfg.method == HTTP_METHOD_POST) {
    esp_http_client_set_header(c, "Content-Type", "application/json");
    esp_http_client_set_post_field(c, body.data(), static_cast<int>(body.size()));
  }
  const esp_err_t err = esp_http_client_perform(c);
  r.code = err == ESP_OK ? esp_http_client_get_status_code(c) : -1;
  esp_http_client_cleanup(c);
  if (r.code != 200) r.body.clear();
  return r;
}

bool isRedirect(int code) { return code == 301 || code == 302 || code == 303 || code == 307 || code == 308; }

CloudLink classifyJson(const std::string& body) {
  cJSON* doc = cJSON_ParseWithLength(body.data(), body.size());
  if (!doc) return CloudLink::ServerError;
  const cJSON* ok = cJSON_GetObjectItemCaseSensitive(doc, "ok");
  CloudLink link = CloudLink::ServerError;
  if (cJSON_IsBool(ok)) {
    if (cJSON_IsTrue(ok)) link = CloudLink::Ok;
    else {
      const cJSON* code  = cJSON_GetObjectItemCaseSensitive(doc, "code");
      const cJSON* error = cJSON_GetObjectItemCaseSensitive(doc, "error");
      const char*  c = cJSON_IsString(code) ? code->valuestring : "";
      if (!strcmp(c, "capacity") || !strcmp(c, "retry") || !strcmp(c, "busy")) link = CloudLink::ServerError;
      else link = cJSON_IsString(error) && !strcmp(error->valuestring, "forbidden") ? CloudLink::BadToken : CloudLink::Rejected;
    }
  }
  cJSON_Delete(doc);
  return link;
}

struct ScriptReply {
  CloudLink   link = CloudLink::Unknown;
  int         httpCode = 0;
  std::string body;
};

ScriptReply classifyFinal(HopResult h) {
  ScriptReply r;
  r.httpCode = h.code;
  if (h.code < 0)                           r.link = CloudLink::NetError;
  else if (h.code == 401 || h.code == 403)  r.link = CloudLink::SignInWall;
  else if (h.code != 200)                   r.link = CloudLink::ServerError;
  else if (!h.json)                         r.link = CloudLink::WebPage;
  else {
    r.link = classifyJson(h.body);
    r.body = std::move(h.body);
  }
  return r;
}

// Apps Script answers with a 302. A working deployment points it at
// script.googleusercontent.com (the real reply); one the device can't use points at a
// Google sign-in page. The Power Automate flow answers directly (403: token or station ID
// refused), and is only ever sent a POST to its signed URL.
ScriptReply callScript(const char* method, const std::string& url, const std::string& body) {
  if (USE_POWER_AUTOMATE) return classifyFinal(hop("POST", POWER_AUTOMATE_URL, body));
  HopResult first = hop(method, url, body);
  if (!isRedirect(first.code)) return classifyFinal(std::move(first));
  if (first.location.rfind("https://script.googleusercontent.com/", 0) == 0) return classifyFinal(hop("GET", first.location, ""));
  ScriptReply r;
  r.httpCode = first.code;
  r.link = (first.location.find("ServiceLogin") != std::string::npos || first.location.find("accounts.google.com") != std::string::npos)
               ? CloudLink::SignInWall : CloudLink::WebPage;
  return r;
}

void setReply(const ScriptReply& reply) {
  CloudLink before;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    before = g_status.link;
    g_status.lastHttpCode = reply.httpCode;
    g_status.link = reply.link;
  }
  if (reply.link != before) ESP_LOGI(TAG, "backend: %s (HTTP %d)", Cloud::linkText(reply.link), reply.httpCode);
}

const char* backendUrl() { return USE_POWER_AUTOMATE ? POWER_AUTOMATE_URL : SCRIPT_URL; }
const char* backendToken() { return USE_POWER_AUTOMATE ? POWER_AUTOMATE_DEVICE_TOKEN : API_TOKEN; }

// A device request on Microsoft: {"type": ..., "token": ..., "device": ...} plus `extra`
std::string deviceRequest(const char* type, const char* key = nullptr, const std::string& value = "") {
  cJSON* d = cJSON_CreateObject();
  cJSON_AddStringToObject(d, "type", type);
  cJSON_AddStringToObject(d, "token", backendToken());
  cJSON_AddStringToObject(d, "device", Telemetry::deviceId());
  if (key) cJSON_AddStringToObject(d, key, value.c_str());
  char* s = cJSON_PrintUnformatted(d);
  std::string out = s ? s : "";
  cJSON_free(s);
  cJSON_Delete(d);
  return out;
}

std::string newRequestId() {
  char id[33];
  snprintf(id, sizeof(id), "%08lx%08lx%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random(),
           (unsigned long)esp_random(), (unsigned long)esp_random());
  return id;
}

std::string print(cJSON* doc) {
  char* s = cJSON_PrintUnformatted(doc);
  std::string out = s ? s : "";
  cJSON_free(s);
  cJSON_Delete(doc);
  return out;
}

std::string urlEncode(const std::string& s) {
  std::string out;
  char buf[4];
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += char(c);
    else {
      snprintf(buf, sizeof(buf), "%%%02X", c);
      out += buf;
    }
  }
  return out;
}

bool writeFile(const std::string& path, const void* data, size_t len);

// The queue is kept on flash too (one JSON body per line), so a restart or a power cut
// (plugging in USB restarts this board; an empty battery shuts it down) never loses a
// check-in that hadn't uploaded yet. Each body keeps its requestId, so a replay is harmless.
std::string pendingPath() { return std::string(Platform::dataDir()) + "/pending.jsonl"; }
bool g_pendingLoaded = false;

void loadPending() {                                     // with g_mutex held, once
  if (g_pendingLoaded) return;
  g_pendingLoaded = true;
  FILE* f = fopen(pendingPath().c_str(), "rb");
  if (!f) return;
  std::deque<std::string> saved;
  std::string line;
  for (int c; (c = fgetc(f)) != EOF;) {
    if (c != '\n') line += char(c);
    else if (!line.empty()) saved.push_back(std::move(line)), line.clear();
  }
  fclose(f);
  if (!line.empty() && line.back() == '}') saved.push_back(std::move(line));   // last line cut short: dropped
  while (saved.size() > MAX_PENDING) saved.pop_front();
  for (auto& b : g_pending) saved.push_back(std::move(b));                    // anything queued before this
  g_pending.swap(saved);
  if (!g_pending.empty()) ESP_LOGI(TAG, "%u queued event(s) from before the restart", unsigned(g_pending.size()));
}

void savePending() {                                     // with g_mutex held
  std::string all;
  for (const auto& b : g_pending) all += b + "\n";
  const std::string path = pendingPath();
  if (all.empty()) remove(path.c_str());
  else if (!writeFile(path, all.data(), all.size())) ESP_LOGW(TAG, "couldn't save the queue");
}

void queue(std::string body) {
  std::lock_guard<std::mutex> lock(g_mutex);
  loadPending();
  if (g_pending.size() >= MAX_PENDING) g_pending.pop_front();
  g_pending.push_back(std::move(body));
  savePending();
  ++g_eventSeq;
}

bool peekPending(std::string& out) {
  std::lock_guard<std::mutex> lock(g_mutex);
  loadPending();
  if (g_pending.empty()) return false;
  out = g_pending.front();
  return true;
}

void popPending(const std::string& uploaded) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_pending.empty() && g_pending.front() == uploaded) {
    g_pending.pop_front();
    savePending();
  }
}

bool queueEmpty() {
  std::lock_guard<std::mutex> lock(g_mutex);
  loadPending();
  return g_pending.empty();
}

// ---- Sync ---------------------------------------------------------------------------
enum class SyncResult : uint8_t { Applied, Deferred, Failed };

SyncResult pullSnapshot() {
  const uint32_t seqBefore = g_eventSeq.load();
  const ScriptReply reply = USE_POWER_AUTOMATE ? callScript("POST", "", deviceRequest("snapshot"))
                                               : callScript("GET", std::string(SCRIPT_URL) + "?action=snapshot&token=" + urlEncode(API_TOKEN), "");
  setReply(reply);
  if (reply.link != CloudLink::Ok) return SyncResult::Failed;
  if (g_eventSeq.load() != seqBefore || !queueEmpty()) {   // our own event isn't in it yet
    g_syncRequested = true;
    return SyncResult::Deferred;
  }
  if (!Inventory::applySnapshot(reply.body)) return SyncResult::Failed;
  std::lock_guard<std::mutex> lock(g_mutex);
  g_lastSyncMs = Platform::millis();
  g_everSynced = true;
  return SyncResult::Applied;
}

// Photos: <dataDir>/items/<barcode>.jpg plus a .hash file. Downloads the ones whose hash
// in the Sheet differs, a few per pass so queued events never wait long.
std::string readSmall(const std::string& path) {
  char buf[96] = "";
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return "";
  const size_t n = fread(buf, 1, sizeof(buf) - 1, f);
  fclose(f);
  return std::string(buf, n);
}

bool writeFile(const std::string& path, const void* data, size_t len) {
  const std::string tmp = path + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb");
  if (!f) return false;
  const bool ok = fwrite(data, 1, len, f) == len;
  fclose(f);
  if (ok && rename(tmp.c_str(), path.c_str()) == 0) return true;
  remove(tmp.c_str());
  return false;
}

std::set<std::string> g_photoFailed;              // failed since the last sync: tried again after the next one

uint32_t syncPhotos(uint32_t budget) {
  uint32_t waiting = 0, done = 0;
  for (const auto& bh : Inventory::photoHashes()) {
    const std::string jpg = Photos::filePath(bh.first), hashFile = jpg.substr(0, jpg.size() - 4) + ".hash";
    if (readSmall(hashFile) == bh.second) continue;
    if (done >= budget || !Network::connected() || g_photoFailed.count(bh.first)) {
      ++waiting;
      continue;
    }
    ++done;
    const ScriptReply reply = USE_POWER_AUTOMATE ? callScript("POST", "", deviceRequest("image", "barcode", bh.first))
                                                 : callScript("GET", std::string(SCRIPT_URL) + "?action=image&token=" + urlEncode(API_TOKEN) +
                                                                         "&barcode=" + urlEncode(bh.first), "");
    if (reply.link != CloudLink::Ok) {
      g_photoFailed.insert(bh.first);
      ++waiting;
      continue;
    }
    cJSON* doc = cJSON_ParseWithLength(reply.body.data(), reply.body.size());
    const cJSON* b64 = doc ? cJSON_GetObjectItemCaseSensitive(doc, "jpg") : nullptr;
    if (cJSON_IsString(b64)) {
      const size_t inLen = strlen(b64->valuestring);
      size_t outLen = 0;
      auto* bytes = static_cast<unsigned char*>(Platform::allocLarge(inLen * 3 / 4 + 4));
      if (bytes && mbedtls_base64_decode(bytes, inLen * 3 / 4 + 4, &outLen, reinterpret_cast<const unsigned char*>(b64->valuestring), inLen) == 0 &&
          writeFile(jpg, bytes, outLen) && writeFile(hashFile, bh.second.data(), bh.second.size())) {
        Photos::changed(bh.first);
        ESP_LOGI(TAG, "photo for %s (%u KB)", bh.first.c_str(), unsigned(outLen / 1024));
      }
      Platform::freeLarge(bytes);
    }
    cJSON_Delete(doc);
  }
  g_photosWaiting = waiting;
  return waiting;
}

void pushMetrics() {
  const SystemMetrics m = Telemetry::read();
  cJSON* d = cJSON_CreateObject();
  cJSON_AddStringToObject(d, "token", backendToken());
  cJSON_AddStringToObject(d, "type", "metrics");
  cJSON_AddStringToObject(d, "requestId", newRequestId().c_str());
  cJSON_AddStringToObject(d, "device", Telemetry::deviceId());
  cJSON_AddNumberToObject(d, "uptime_s", m.uptimeSec);
  cJSON_AddNumberToObject(d, "heap_free", m.heapFree);
  cJSON_AddNumberToObject(d, "heap_min", m.heapMin);
  cJSON_AddNumberToObject(d, "heap_max_alloc", m.heapMaxAlloc);
  cJSON_AddNumberToObject(d, "heap_total", m.heapTotal);
  cJSON_AddNumberToObject(d, "psram_free", m.psramFree);
  cJSON_AddNumberToObject(d, "psram_total", m.psramTotal);
  cJSON_AddNumberToObject(d, "temp_c", roundf(m.chipTempC * 10) / 10);
  cJSON_AddNumberToObject(d, "rssi", m.wifiRssi);
  cJSON_AddNumberToObject(d, "cpu_mhz", m.cpuMhz);
  cJSON_AddStringToObject(d, "reset_reason", m.resetReason);
  const BatteryStatus b = Power::battery();
  cJSON_AddNumberToObject(d, "battery", b.percent);
  cJSON_AddNumberToObject(d, "battery_v", roundf(b.volts * 1000) / 1000);
  cJSON_AddStringToObject(d, "battery_state", Power::stateText(b.state));
  cJSON_AddNumberToObject(d, "battery_health", b.healthPercent);
  cJSON_AddNumberToObject(d, "battery_cycles", roundf(b.cycles * 100) / 100);
  if (b.minutesLeft != UINT32_MAX) cJSON_AddNumberToObject(d, "battery_min_left", b.minutesLeft);
  cJSON_AddNumberToObject(d, "battery_hours", b.hoursOnBattery);
  cJSON_AddBoolToObject(d, "low_power", Power::lowPower());
  cJSON_AddBoolToObject(d, "haptics", Haptics::present());
  cJSON_AddStringToObject(d, "camera", Camera::sensor());
  cJSON_AddStringToObject(d, "motion", Motion::present() ? Motion::chip() : "none");
  cJSON_AddStringToObject(d, "orientation", Rotation::name(Rotation::shown()));
  cJSON_AddStringToObject(d, "fw_version", BESS_VERSION);
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    cJSON_AddNumberToObject(d, "pending", double(g_pending.size()));
  }
  setReply(callScript("POST", backendUrl(), print(d)));
}

bool elapsed(uint32_t now, uint32_t since, uint32_t waitMs) { return now - since >= waitMs; }
bool isSetupProblem(CloudLink l) { return l == CloudLink::SignInWall || l == CloudLink::BadToken; }

void netTask(void*) {
  uint32_t lastAcceptedUpload = 0;
  bool snapshotHold = false;
  uint32_t uploadFrom = 0, uploadWait = 0, syncFrom = 0, syncWait = 0, metricsFrom = 0, metricsWait = 0;
  uint32_t photoFrom = 0, photoWait = 0, photosLeft = 0;   // photos still to fetch after the last sync
  bool timeStarted = false;
  for (;;) {
    if (!Network::connected()) {
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    if (!timeStarted) {                          // real clock for event timestamps
      esp_sntp_config_t sc = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
      esp_netif_sntp_init(&sc);
      timeStarted = true;
    }
    const uint32_t now = Platform::millis();
    const bool     lowPower = Power::lowPower();

    // 1) Upload queued events/projects, oldest first, one per pass
    if (snapshotHold && elapsed(now, lastAcceptedUpload, SNAPSHOT_HOLD_AFTER_UPLOAD_MS)) snapshotHold = false;
    const bool uploadDue = elapsed(now, uploadFrom, uploadWait);
    std::string body;
    const bool hasPending = uploadDue ? peekPending(body) : !queueEmpty();
    if (hasPending && uploadDue) {
      const ScriptReply reply = callScript("POST", backendUrl(), body);
      setReply(reply);
      uploadFrom = Platform::millis();
      if (USE_POWER_AUTOMATE && reply.link == CloudLink::Ok) {
        lastAcceptedUpload = uploadFrom;
        snapshotHold = true;
      }
      if (reply.link == CloudLink::Ok || reply.link == CloudLink::Rejected) {   // retrying can't fix bad data
        popPending(body);
        uploadWait = 0;
      } else {
        uploadWait = isSetupProblem(reply.link) ? CONFIG_ERROR_RETRY_MS : UPLOAD_RETRY_MS;
      }
    }
    // 2) Sync only with an empty queue, so Sheets already has our latest events; then photos.
    //    Low Power Mode: every 15 minutes, a couple of photos at a time and no catching up.
    //    Events still upload straight away (step 1): they're the data that matters.
    else if (!hasPending && !snapshotHold && (g_syncRequested.exchange(false) ||
                             elapsed(now, syncFrom, lowPower && syncWait == SYNC_INTERVAL_MS ? LOW_POWER_SYNC_MS : syncWait))) {
      const SyncResult result = pullSnapshot();
      syncFrom = Platform::millis();
      if (result != SyncResult::Failed) syncWait = SYNC_INTERVAL_MS;
      else syncWait = isSetupProblem(Cloud::status().link) ? CONFIG_ERROR_RETRY_MS : SYNC_FAIL_RETRY_MS;
      if (result == SyncResult::Applied) {
        g_photoFailed.clear();
        photosLeft = syncPhotos(lowPower ? 2 : PHOTOS_PER_SYNC);
        photoFrom  = Platform::millis();
        photoWait  = PHOTO_PASS_MS;
      }
    }
    // 2b) More photos to fetch: a few more per pass between events, without pulling the whole
    //     snapshot again each time. A pass that gets nothing (photo calls failing) backs off.
    //     Low Power Mode leaves the rest for the next sync.
    else if (!hasPending && photosLeft && !lowPower && elapsed(now, photoFrom, photoWait)) {
      const uint32_t before = photosLeft;
      photosLeft = syncPhotos(PHOTOS_PER_SYNC);
      photoFrom  = Platform::millis();
      photoWait  = photosLeft < before ? PHOTO_PASS_MS : SYNC_FAIL_RETRY_MS;
    }

    // 3) Telemetry (rarer while events wait: each POST is a whole TLS handshake)
    uint32_t metricsDue = hasPending ? std::max(metricsWait, METRICS_BUSY_INTERVAL_MS) : metricsWait;
    if (lowPower) metricsDue = std::max(metricsDue, LOW_POWER_METRICS_MS);
    if (elapsed(Platform::millis(), metricsFrom, metricsDue)) {
      metricsFrom = Platform::millis();
      metricsWait = METRICS_INTERVAL_MS;
      pushMetrics();
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}
}  // namespace

void Cloud::begin() {
  if (!*backendUrl() || (USE_POWER_AUTOMATE && !*POWER_AUTOMATE_DEVICE_TOKEN)) {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_status.link = CloudLink::NotSetUp;
    ESP_LOGW(TAG, "no backend URL/token in secrets.local.h: sync is off");
    return;
  }
  ESP_LOGI(TAG, "backend: %s, station %s", Cloud::backendName(), Telemetry::deviceId());
  xTaskCreatePinnedToCore(netTask, "cloud", 12288, nullptr, 2, nullptr, 0);
}

void Cloud::sendEvent(const char* action, const std::string& barcode, const std::string& cls, const std::string& person,
                      const std::string& project) {
  cJSON* d = cJSON_CreateObject();
  cJSON_AddStringToObject(d, "token", backendToken());
  cJSON_AddStringToObject(d, "type", "event");
  cJSON_AddStringToObject(d, "requestId", newRequestId().c_str());   // kept for every retry
  cJSON_AddStringToObject(d, "action", action);
  cJSON_AddStringToObject(d, "barcode", barcode.c_str());
  cJSON_AddStringToObject(d, "class", cls.c_str());
  cJSON_AddStringToObject(d, "person", person.c_str());
  cJSON_AddStringToObject(d, "project", project.c_str());
  cJSON_AddStringToObject(d, "device", Telemetry::deviceId());
  const time_t t = time(nullptr);
  if (t > 1700000000) cJSON_AddNumberToObject(d, "ts", double(t) * 1000);   // only once NTP has synced
  queue(print(d));
}

void Cloud::createProject(const std::string& name, const std::string& cls, const std::string& by) {
  cJSON* d = cJSON_CreateObject();
  cJSON_AddStringToObject(d, "token", backendToken());
  cJSON_AddStringToObject(d, "type", "project");
  cJSON_AddStringToObject(d, "requestId", newRequestId().c_str());
  cJSON_AddStringToObject(d, "name", name.c_str());
  cJSON_AddStringToObject(d, "class", cls.c_str());
  cJSON_AddStringToObject(d, "by", by.c_str());
  cJSON_AddStringToObject(d, "device", Telemetry::deviceId());
  queue(print(d));
}

void Cloud::requestSync() { g_syncRequested = true; }

CloudStatus Cloud::status() {
  const NetworkStatus n = Network::status();
  std::lock_guard<std::mutex> lock(g_mutex);
  loadPending();
  CloudStatus s    = g_status;
  s.wifiConnected  = n.state == NetworkState::Connected;
  s.wifiRssi       = n.rssi;
  s.pendingEvents  = static_cast<uint32_t>(g_pending.size());
  s.lastSyncAgoSec = g_everSynced ? (Platform::millis() - g_lastSyncMs) / 1000 : UINT32_MAX;
  s.photosWaiting  = g_photosWaiting.load();
  return s;
}

const char* Cloud::backendName() { return USE_POWER_AUTOMATE ? "Excel" : "Sheets"; }

const char* Cloud::linkText(CloudLink link) {
  switch (link) {
    case CloudLink::Unknown:     return "not contacted yet";
    case CloudLink::Ok:          return "OK";
    case CloudLink::NetError:    return "can't connect";
    case CloudLink::SignInWall:  return USE_POWER_AUTOMATE ? "station not allowed (token or ID)" : "needs public deployment";
    case CloudLink::WebPage:     return "got a web page (Wi-Fi login?)";
    case CloudLink::BadToken:    return "wrong API token";
    case CloudLink::Rejected:    return "rejected last request";
    case CloudLink::ServerError: return "server error";
    case CloudLink::NotSetUp:    return "not set up";
  }
  return "unknown";
}
