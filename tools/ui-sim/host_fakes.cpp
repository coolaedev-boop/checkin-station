// Fakes for the host tests (host_tests.cpp) and the inventory benchmark: just what
// src/Inventory.cpp needs. No LVGL. Single-threaded, and the std::mutex stub is a no-op.
#include "Cloud.h"
#include <LittleFS.h>
#include <string>
#include <vector>

SerialStub   Serial;
LittleFSStub LittleFS;

namespace hostfake {
uint32_t                 nowMs = 0;
std::vector<std::string> events;
}  // namespace hostfake

uint32_t millis() { return hostfake::nowMs; }

void Cloud::sendEvent(const char* action, const std::string& barcode, const std::string& cls,
                      const std::string& person, const std::string& project) {
  hostfake::events.push_back(std::string(action) + "|" + barcode + "|" + cls + "|" + person + "|" + project);
}
