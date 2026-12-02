#pragma once
#include <atomic>
#include <stdint.h>
#include <string>
#include <vector>

namespace Sim {
extern std::atomic<uint32_t> now;          // simulated milliseconds (Platform::millis and the LVGL tick)
extern std::string           dataDir;
inline int                   backlight = 100;
inline std::atomic<float>    batteryVolts{3.95f};
inline std::string           cameraCode = "012345678905";   // what the simulated camera sees ("" = nothing)
inline int                   haptics[8] = {};
inline std::vector<std::string> events;    // what Cloud would have uploaded
}  // namespace Sim
