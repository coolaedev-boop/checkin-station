#pragma once
#include "Device.h"

namespace Boot {
void run();   // the whole start-up sequence; call from a background task, not the LVGL task
}
