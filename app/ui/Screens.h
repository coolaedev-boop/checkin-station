#pragma once
// ============================================================================
//  The screens and the router between them (Ui.cpp). Each screen builds into its
//  own full-screen container on the main LVGL screen, hidden until shown. Switching
//  is instant (no transitions): one full redraw, then only what changes.
//  LVGL isn't thread-safe: everything here runs on the LVGL task only.
// ============================================================================
#include "lvgl.h"
#include "Device.h"
#include "Session.h"
#include <stdint.h>
#include <string>

enum class ScreenId : uint8_t { SignOn, CheckIn, CheckOut, Pin, Settings, Bluetooth, Wifi, Count };

namespace Nav {
void     go(ScreenId id);        // Check In/Out need someone signed on; Settings pages need the PIN
ScreenId current();
void     back();                 // leave Settings: Check In if signed on, else Sign On
void     unlockSettings();
void     signedOn();             // Continue pressed: Check In, plus any item scanned before sign-on
void     logOut();               // asks first if the cart or returns aren't empty
void     signOut(const char* toast);
}  // namespace Nav

namespace Chrome {
void build(lv_obj_t* scr);       // background image, title, status icons, session pill, tabs, gear
void buildOverlay();             // toast + dialogs, on the top layer
void destroyOverlay();           // before rebuilding for the other orientation
void layout(ScreenId shown);
void refreshSession();
void refreshStatus();            // 1 Hz
// Status panel: tap the top-right icons for battery, Wi-Fi, scanner and Sheets at a glance
void openStatusPanel();          // (opening it again closes it)
void closeStatusPanel();
bool statusPanelOpen();
void refreshStatusPanel();
std::string batteryLine(const BatteryStatus& b);   // "Charging · about 45 min to full", also in Settings
void toast(const std::string& text, bool warning = false);
void hideToast();
// A two-button question over everything. onYes runs if the right button is pressed.
void confirm(const char* title, const std::string& body, const char* no, const char* yes, void (*onYes)());
void closeConfirm();
bool confirmOpen();
void reshowConfirm();            // the last one again (after the screen turns)
}  // namespace Chrome

// Too low to start: an empty battery on black (green bolt once charging). Its own screen.
namespace DeadBatteryScreen {
void show(bool charging);
void close();                    // after another screen was loaded
}

namespace LoadingScreen {
void show(void (*onDone)());     // its own LVGL screen with the moving wave; onDone once boot finishes
}

namespace TextEntry {
// Full-screen text field and keyboard (Wi-Fi password, new project name).
void build(lv_obj_t* scr);
void open(const char* title, const char* placeholder, bool secret, size_t maxLen, void (*onDone)(const std::string&));
bool isOpen();
void close();
void setHint(const char* hint);  // e.g. "at least 8 characters"
void setText(const char* text);
void saveForRebuild();           // before the screen turns...
void restoreAfterRebuild();      // ...and after the rebuild: open again as it was
}

// Camera barcode scanning over everything; codes go to the scanner queue. Only with a camera.
namespace CameraScreen {
void build(lv_obj_t* scr);
bool open();
bool isOpen();
void close();
void saveForRebuild();           // before the screen turns (closes the camera)...
void restoreAfterRebuild();      // ...and after: open again
}

namespace SignOnScreen {
void build(lv_obj_t* screen);
void refresh();
void reset();
}

namespace CheckInScreen {
void build(lv_obj_t* screen);
void onShow();
void onScan(const std::string& barcode);
void refresh();
void reset();
}

namespace CheckOutScreen {
void build(lv_obj_t* screen);
void onShow();
void onScan(const std::string& barcode);
void refresh();
void cartToast(Session::AddResult r, const std::string& barcode);
}

namespace PinScreen {
void build(lv_obj_t* screen);
void onShow();
}

namespace SettingsScreen {
void build(lv_obj_t* screen);
void tick();
}

namespace BluetoothScreen {
void build(lv_obj_t* screen);
void onShow();
void tick();
void refreshList();
}

namespace WifiScreen {
void build(lv_obj_t* screen);
void onShow();
void tick();
bool refreshList();              // false: a finger is down, try again next pass
}
