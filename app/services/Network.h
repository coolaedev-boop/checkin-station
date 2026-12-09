#pragma once
// ============================================================================
//  Network: owns Wi-Fi (on the board's ESP32-C6 radio). Joins the saved network
//  (or the default in secrets.local.h), keeps it connected, scans, and joins one
//  picked in Settings. A new network is only saved once it actually connects, so a
//  mistyped password never strands the device offline.
// ============================================================================
#include <stdint.h>
#include <string>
#include <vector>

enum class WifiSecurity : uint8_t {
  Open,         // no password
  Password,     // WPA2/WPA3 personal
  Enterprise,   // username + password. Not supported
  Legacy,       // WEP or WPA1. Not supported
};

struct WifiNetwork {
  std::string  ssid;
  int8_t       rssi;
  WifiSecurity security;
};

enum class NetworkState : uint8_t { Offline, Connecting, Connected };

enum class JoinResult : uint8_t { None, Joining, Joined, WrongPassword, NotFound, Failed };

struct NetworkStatus {
  NetworkState state;
  std::string  ssid;
  int8_t       rssi;
  bool         scanning;
  bool         hasSaved;
  JoinResult   join;
  std::string  joinSsid;
};

namespace Network {
void                     begin();
void                     scan();
std::vector<WifiNetwork> networks();          // last search, strongest first, one entry per name
uint32_t                 networksRevision();
void                     join(const std::string& ssid, const std::string& password);
void                     forget();
bool                     connected();
NetworkStatus            status();
}  // namespace Network
