// Simulator stand-ins for the device services: deterministic, no radios, no network.
// The app code above them (core/ and ui/) is exactly what runs on the P4.
#include "Camera.h"
#include "CameraFeed.h"
#include "CameraView.h"
#include "Cloud.h"
#include "Config.h"
#include "Device.h"
#include "Network.h"
#include "Photos.h"
#include "Platform.h"
#include "Scanner.h"
#include "sim.h"
#include "Ean13.h"
#include <algorithm>
#include <vector>
#include <deque>
#include <mutex>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <thread>
#include <zlib.h>
#include <chrono>

// ---- Platform ------------------------------------------------------------------------
namespace Sim {
std::atomic<uint32_t> now{0};
std::string           dataDir = "build/bess/data";
}

uint32_t    Platform::millis() { return Sim::now.load(); }
const char* Platform::dataDir() { return Sim::dataDir.c_str(); }
void*       Platform::allocLarge(size_t bytes) { return malloc(bytes); }
void        Platform::freeLarge(void* p) { free(p); }
bool        Platform::inflate(const uint8_t* z, size_t zLen, uint8_t* out, size_t outLen) {
  uLongf n = outLen;
  return uncompress(out, &n, z, zLen) == Z_OK && n == outLen;
}
void        Platform::log(const char* tag, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  fprintf(stderr, "[%s] ", tag);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
  va_end(ap);
}

// ---- Device ----------------------------------------------------------------------------
void Telemetry::begin() {}
SystemMetrics Telemetry::read() {
  return {Platform::millis() / 1000 + 7980, 412 * 1024, 371 * 1024, 300 * 1024, 768 * 1024,
          27 * 1024 * 1024, 32 * 1024 * 1024, 37.0f, -49, 400, "power_on"};
}
const char* Telemetry::deviceId() { return "SIM000000001"; }

// Battery: a steady 3.95 V cell, polled every 2 s of simulated time on its own thread
// (like the P4's power task). The estimator in core/ turns it into the status shown.
void PowerHw::begin(void (*poll)()) {
  std::thread([poll] {
    uint32_t last = Sim::now.load();
    for (;;) {
      const uint32_t now = Sim::now.load();
      if (now - last >= PowerHw::POLL_MS) {
        last = now;
        poll();
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  }).detach();
}
float PowerHw::cellVolts() { return Sim::batteryVolts.load(); }
void  PowerHw::setBacklight(int percent) { Sim::backlight = percent; }
void  PowerHw::shutDownEmpty(float volts) {   // the board shows the empty battery and sleeps; here it just says so
  BESS_LOG("power", "simulated shutdown: battery empty at %.2f V", volts);
}

// ---- Camera: a synthetic picture of a real barcode (Sim::cameraCode), drawn upright and
// turned the way the real sensor's picture is, then through the real CameraFeed/ZXing path.
namespace {
std::atomic<bool> g_camRun{false};
std::thread       g_camThread;
}
void        Camera::begin() {}
bool        Camera::present() { return true; }
const char* Camera::sensor() { return "OV5647 (simulated)"; }
bool        Camera::isOpen() { return g_camRun.load(); }
bool        Camera::open(int pw, int ph, int rotationCW) {
  if (g_camRun) return true;
  if (!CameraFeed::start(pw, ph, rotationCW)) return false;
  g_camRun = true;
  g_camThread = std::thread([rotationCW] {
    constexpr int FW = 800, FH = 640;                       // the OV5647 mode the firmware uses
    const bool swap = rotationCW == 90 || rotationCW == 270;
    const int  uw = swap ? FH : FW, uh = swap ? FW : FH;
    std::vector<uint16_t> upright(size_t(uw) * uh), frame(size_t(FW) * FH);
    for (uint32_t n = 0; g_camRun; ++n) {
      const std::string code = Sim::cameraCode;
      if (code.empty()) std::fill(upright.begin(), upright.end(), uint16_t(0x8410));
      else Ean13::draw(upright.data(), uw, uh, code.size() == 12 ? "0" + code : code, 4, n);
      // turn it back the other way: the preview turns it upright again
      CameraView::preview(upright.data(), uw, uh, uw, (360 - rotationCW) % 360, frame.data(), FW, FH);
      CameraFeed::onFrame(frame.data(), FW, FH, FW);
      CameraFeed::decodeOnce();
      std::this_thread::sleep_for(std::chrono::milliseconds(40));
    }
  });
  return true;
}
void Camera::close() {
  if (!g_camRun) return;
  g_camRun = false;
  g_camThread.join();
  CameraFeed::stop();
}

void        Motion::begin() {}
bool        Motion::present() { return false; }
const char* Motion::chip() { return "none"; }

void Haptics::begin() {}
bool Haptics::present() { return false; }   // like the board today: no vibration motor, no motion sensor
void Haptics::play(Effect e) { ++Sim::haptics[static_cast<int>(e)]; }

// ---- Cloud: records what would be uploaded --------------------------------------------
void Cloud::begin() {}
void Cloud::sendEvent(const char* action, const std::string& barcode, const std::string& cls,
                      const std::string& person, const std::string& project) {
  Sim::events.push_back(std::string(action) + " " + barcode + " " + cls + "/" + person + "/" + project);
}
void Cloud::createProject(const std::string& name, const std::string& cls, const std::string& by) {
  Sim::events.push_back("project " + name + " " + cls + " " + by);
}
void        Cloud::requestSync() {}
CloudStatus Cloud::status() { return {true, -49, 200, CloudLink::Ok, 0, 75, 0}; }
const char* Cloud::linkText(CloudLink) { return "OK"; }
const char* Cloud::backendName() { return USE_POWER_AUTOMATE ? "Excel" : "Sheets"; }

// ---- Network ------------------------------------------------------------------------------
void Network::begin() {}
void Network::scan() {}
std::vector<WifiNetwork> Network::networks() {
  return {{"School-Staff", -49, WifiSecurity::Password},
          {"School-Guest", -58, WifiSecurity::Open},
          {"Library", -71, WifiSecurity::Enterprise}};
}
uint32_t      Network::networksRevision() { return 1; }
void          Network::join(const std::string&, const std::string&) {}
void          Network::forget() {}
bool          Network::connected() { return true; }
NetworkStatus Network::status() {
  return {NetworkState::Connected, "School-Staff", -49, false, true, JoinResult::None, ""};
}

// ---- Scanner: scans come from Sim::scan() -----------------------------------------------
namespace {
std::mutex              g_mutex;
std::deque<std::string> g_scans;
}
void Scanner::begin() {}
void Scanner::discover(bool) {}
std::vector<ScannerInfo> Scanner::found() {
  return {{"NETUM NT-1228BC", "aa:bb:cc:dd:ee:01", 0, -52}, {"Barcode Scanner HID", "aa:bb:cc:dd:ee:02", 0, -67}};
}
uint32_t Scanner::foundRevision() { return 1; }
void     Scanner::connect(const ScannerInfo&) {}
void     Scanner::forget() {}
bool     Scanner::nextBarcode(std::string& out) {
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_scans.empty()) return false;
  out = g_scans.front();
  g_scans.pop_front();
  return true;
}
void Scanner::simulateScan(const std::string& code) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_scans.push_back(code);
}
void Scanner::inject(const std::string& code) { simulateScan(code); }
ScannerStatus Scanner::status() { return {ScannerState::Connected, "NETUM NT-1228BC", "aa:bb:cc:dd:ee:01", true}; }
