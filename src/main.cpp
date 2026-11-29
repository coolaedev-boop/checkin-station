// ============================================================================
//  Check-in station: the whole app, wired together.
//
//  Core 0: Scanner task (Bluetooth)  +  Network task (Wi-Fi)  +  Cloud task (Apps Script)
//  Core 1: this loop, the UI task (touchscreen / LVGL)
//  The modules talk only through their APIs; see README.md for the map.
// ============================================================================
#include <Arduino.h>
#include <LittleFS.h>
#include "Cloud.h"
#include "Display.h"
#include "Inventory.h"
#include "LineFramer.h"
#include "Network.h"
#include "Scanner.h"
#include "Telemetry.h"
#include "Ui.h"
#include "UiTiming.h"

// The UI runs on this loop task. LVGL's JPEG decoder puts a 4 KB buffer on the stack,
// which overflows the default 8 KB stack and reboots the board when an item image loads.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

// Type a barcode into the Serial Monitor + Enter to fake a scan (no scanner needed).
// At most SERIAL_BYTES_PER_PASS bytes per loop pass, so pasting a wall of text can't keep
// the loop from drawing and reading the touchscreen (the rest waits in the UART buffer);
// a line longer than a barcode can be is dropped whole, up to its newline.
constexpr int SERIAL_BYTES_PER_PASS = 256;         // a few lines' worth; ~22 ms of 115200 baud
static void readSerialScans() {
  static LineFramer<Scanner::BARCODE_MAX_LEN> framer;
  for (int n = 0; n < SERIAL_BYTES_PER_PASS && Serial.available(); ++n) {
    if (framer.push(static_cast<char>(Serial.read()))) Scanner::simulateScan(framer.line());
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  LittleFS.begin(true);          // flash storage: item images + cached Sheets data

  Telemetry::begin();
  Inventory::begin();            // cached data first, so the screen has something to show

  if (!Display::begin()) {
    Serial.println("[main] display failed to start, halting");
    while (true) delay(1000);
  }
  Ui::begin();

  Scanner::begin();              // Bluetooth task on core 0
  Network::begin();              // Wi-Fi task on core 0: saved network, or config.h's
  Cloud::begin();                // Apps Script task on core 0, waits for Wi-Fi
}

void loop() {
#if UI_TIMING_DIAG
  static UiTiming::Window timing;
  const uint32_t t0 = micros();
  readSerialScans();
  const uint32_t t1 = micros();
  Ui::update();
  const uint32_t t2 = micros();
  Display::tick();
  const uint32_t t3 = micros();
  uint32_t flushUs = 0, flushMaxUs = 0, flushes = 0;
  Display::takeFlushStats(flushUs, flushMaxUs, flushes);
  timing.addPass(t1 - t0, t2 - t1, t3 - t2, flushUs, flushMaxUs, flushes);
  static char report[224];
  if (timing.report(millis(), report, sizeof(report))) Serial.println(report);
#else
  readSerialScans();
  Ui::update();                  // scans, data changes, search results -> screen
  Display::tick();               // LVGL redraws whatever changed
#endif
  delay(5);
}
