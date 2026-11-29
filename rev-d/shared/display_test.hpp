#pragma once
#include "lvgl.h"

namespace terminal {
struct TouchSample {
    unsigned presses = 0;
    lv_point_t point{};
};

// Keep this instance alive for the lifetime of the diagnostic screen.
class DisplayTest {
public:
    void mount(lv_obj_t* screen);
    const TouchSample& sample() const { return sample_; }

private:
    static void onTouch(lv_event_t* event);
    TouchSample sample_{};
    lv_obj_t* status_ = nullptr;
};
}
