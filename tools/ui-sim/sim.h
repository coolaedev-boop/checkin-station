#pragma once
// Hooks into the fakes (fakes.cpp) for the simulator's test script (main.cpp).
#include "Scanner.h"
#include <deque>
#include <stdint.h>
#include <string>
#include <vector>

namespace sim {
extern uint32_t                 nowMs;          // millis() and the LVGL tick
extern std::vector<std::string> events;         // "action|barcode|class|person|project" per Cloud::sendEvent
extern std::deque<std::string>  scans;          // barcodes waiting for Scanner::nextBarcode
extern uint32_t                 foundRev, networksRev;
extern int                      discoverCalls, wifiScanCalls, connectCalls, syncCalls;
extern std::string              joined;         // last Network::join() SSID
extern std::vector<ScannerInfo>  found;          // what Scanner::found() returns
extern ScannerStatus             scannerStatus;  // what Scanner::status() returns
extern std::string               connectedTo;    // address of the last Scanner::connect()
extern int                       scansPopped;    // Scanner::nextBarcode() calls that returned one
extern uint32_t                  msPerScan;      // nowMs advances this much per popped scan
}  // namespace sim
