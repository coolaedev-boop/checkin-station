#pragma once
// ============================================================================
//  Cloud: the backend, Google Apps Script (apps-script/station/Code.gs) or the Microsoft
//  version (power-platform/, when POWER_AUTOMATE_URL is set), in its own background task. Wi-Fi belongs to Network; Cloud just waits until it's up.
//
//  - Uploads check-in/out events (queued, retried until Sheets confirms them)
//  - Uploads projects made with Create Project on the sign-in screen
//  - Pulls the roster, projects and items every few minutes, then downloads any
//    item photo whose hash changed
//  - Pushes chip telemetry every minute
//  Nothing here blocks the UI: every call just drops work on a queue.
// ============================================================================
#include <stdint.h>
#include <string>

// What the last Apps Script reply meant. Settings shows this in words.
enum class CloudLink : uint8_t {
  Unknown,      // nothing sent yet
  Ok,           // Apps Script answered {"ok":true}
  NetError,     // DNS / TLS / timeout
  SignInWall,   // Google wants a login: SCRIPT_URL isn't an "Anyone" deployment
  WebPage,      // HTML instead of JSON: Wi-Fi login page, or the script crashed
  BadToken,     // {"ok":false,"error":"forbidden"}: API token doesn't match TOKEN in Code.gs
  Rejected,     // {"ok":false,...} for that one request; a rejected event is dropped
  ServerError,  // any other HTTP status (404 = wrong URL or deleted deployment)
  NotSetUp,     // no script URL in secrets.local.h
};

struct CloudStatus {
  bool      wifiConnected;
  int8_t    wifiRssi;         // dBm
  int       lastHttpCode;     // last HTTP status seen: <0 = network error, 0 = none yet
  CloudLink link;
  uint32_t  pendingEvents;    // check-ins/outs and new projects still waiting to upload
  uint32_t  lastSyncAgoSec;   // seconds since data was last pulled (UINT32_MAX = never)
  uint32_t  photosWaiting;    // item photos still to download
};

namespace Cloud {
void begin();                // start the background task. Call after Network::begin()

// Queue a check-in/out for upload. Never blocks; safe to call from the UI.
void sendEvent(const char* action, const std::string& barcode, const std::string& className,
               const std::string& person, const std::string& project);
// Queue a new project (Create Project). Sheets ignores a name that already exists.
void createProject(const std::string& name, const std::string& className, const std::string& by);

void        requestSync();   // pull fresh roster + items as soon as possible
CloudStatus status();
const char* linkText(CloudLink link);
const char* backendName();   // "Excel" (Microsoft) or "Sheets" (Google), for Settings and the status panel
}  // namespace Cloud
