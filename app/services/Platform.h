#pragma once
// ============================================================================
//  Platform: the few things the shared app code needs from whatever it runs on
//  (the ESP32-P4 firmware or the Mac simulator). Each side implements these.
// ============================================================================
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

namespace Platform {
uint32_t    millis();                       // since boot; wraps after 49.7 days (use unsigned subtraction)
const char* dataDir();                      // writable folder for the cache and photos, no trailing slash
void        log(const char* tag, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void*       allocLarge(size_t bytes);       // big buffers (photos, generated images): PSRAM on the device
void        freeLarge(void* p);
// zlib-inflate exactly outLen bytes (the compressed backgrounds). false if the data is bad.
bool        inflate(const uint8_t* z, size_t zLen, uint8_t* out, size_t outLen);
}  // namespace Platform

#define BESS_LOG(tag, ...) Platform::log(tag, __VA_ARGS__)
