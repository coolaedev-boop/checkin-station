#pragma once
// ============================================================================
//  Scanner: finds and connects to Bluetooth LE barcode scanners (BLE runs on the
//  board's ESP32-C6 radio), turns their data into barcodes, and remembers the
//  last scanner across reboots. HID (keyboard) and serial-style BLE scanners both work.
// ============================================================================
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

struct ScannerInfo {
  std::string name;
  std::string address;
  uint8_t     addressType;
  int         rssi;
};

enum class ScannerState : uint8_t { Idle, Discovering, Connecting, Connected };

struct ScannerStatus {
  ScannerState state;
  std::string  name;
  std::string  address;
  bool         hasSavedDevice;
};

namespace Scanner {
constexpr size_t BARCODE_MAX_LEN = 63;

void                     begin();
void                     discover(bool scannersOnly = true);
std::vector<ScannerInfo> found();
uint32_t                 foundRevision();
void                     connect(const ScannerInfo& device);
void                     forget();
bool                     nextBarcode(std::string& out);
void                     simulateScan(const std::string& code);
void                     inject(const std::string& code);   // another source (the camera): same queue as the scanner
ScannerStatus            status();
}  // namespace Scanner
