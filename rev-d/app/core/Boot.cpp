// Boot sequence, shared by the firmware and the simulator. Runs on a background task
// while the loading screen animates; Boot::progress() is what that screen shows.
#include "Boot.h"
#include "Camera.h"
#include "Cloud.h"
#include "Device.h"
#include "Inventory.h"
#include "Network.h"
#include "Photos.h"
#include "Platform.h"
#include "Scanner.h"
#include <atomic>

namespace {
std::atomic<uint8_t>  g_percent{0};
std::atomic<uint16_t> g_done{0}, g_total{0};
std::atomic<bool>     g_finished{false};

void photoProgress(uint32_t done, uint32_t total) {
  g_done  = static_cast<uint16_t>(done);
  g_total = static_cast<uint16_t>(total);
  g_percent = static_cast<uint8_t>(20 + (total ? 65 * done / total : 65));   // photos are 20-85%
}
}  // namespace

Boot::Progress Boot::progress() { return {g_percent.load(), g_done.load(), g_total.load(), g_finished.load()}; }

void Boot::run() {
  const uint32_t t0 = Platform::millis();
  g_percent = 5;
  Telemetry::begin();
  Power::begin();
  Haptics::begin();
  Motion::begin();                    // auto-rotate, if a sensor is fitted
  Camera::begin();                    // camera barcode scanning, if a camera is fitted
  g_percent = 10;
  Inventory::begin();                 // cached Sheets data: the screens have something to show
  g_percent = 20;
  Photos::preload(photoProgress);     // every photo decoded now, so scans never wait on a JPEG
  g_percent  = 100;
  g_finished = true;                  // the UI opens now; it never waits on the radios
  BESS_LOG("boot", "ready in %lu ms", static_cast<unsigned long>(Platform::millis() - t0));

  // The radios are on the ESP32-C6. If it's slow to answer, the screens already work
  // and the status icons simply stay grey until it does.
  Network::begin();                   // Wi-Fi
  Cloud::begin();                     // Apps Script task, waits for Wi-Fi
  Scanner::begin();                   // Bluetooth: reconnects to the saved scanner
  BESS_LOG("boot", "radios started at %lu ms", static_cast<unsigned long>(Platform::millis() - t0));
}
