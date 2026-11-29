#pragma once
// Tiny NVS key/value store, the same shape as Arduino's Preferences that the S3 code used.
#include "nvs.h"
#include <string>

class Prefs {
 public:
  bool begin(const char* ns) { return nvs_open(ns, NVS_READWRITE, &h_) == ESP_OK; }

  std::string getString(const char* key, const char* def = "") const {
    size_t n = 0;
    if (!h_ || nvs_get_str(h_, key, nullptr, &n) != ESP_OK || n == 0) return def;
    std::string s(n, '\0');
    if (nvs_get_str(h_, key, &s[0], &n) != ESP_OK) return def;
    s.resize(n - 1);
    return s;
  }
  uint8_t getU8(const char* key, uint8_t def = 0) const {
    uint8_t v = def;
    if (h_) nvs_get_u8(h_, key, &v);
    return v;
  }
  bool isKey(const char* key) const {
    size_t n = 0;
    return h_ && nvs_get_str(h_, key, nullptr, &n) == ESP_OK;
  }
  void putString(const char* key, const std::string& v) {
    if (h_ && nvs_set_str(h_, key, v.c_str()) == ESP_OK) nvs_commit(h_);
  }
  void putU8(const char* key, uint8_t v) {
    if (h_ && nvs_set_u8(h_, key, v) == ESP_OK) nvs_commit(h_);
  }
  void remove(const char* key) {
    if (h_ && nvs_erase_key(h_, key) == ESP_OK) nvs_commit(h_);
  }
  void clear() {
    if (h_ && nvs_erase_all(h_) == ESP_OK) nvs_commit(h_);
  }

 private:
  nvs_handle_t h_ = 0;
};
