#include "display_test.hpp"

namespace terminal {
void DisplayTest::mount(lv_obj_t* screen) {
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x13212b), 0);
    auto* title = lv_label_create(screen);
    lv_label_set_text(title, "Display and touch");
    lv_obj_set_style_text_color(title, lv_color_white(), 0);
#if LV_FONT_MONTSERRAT_28
    lv_obj_set_style_text_font(title, &lv_font_montserrat_28, 0);
#endif
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 36, 32);
    status_ = lv_label_create(screen);
    lv_obj_set_style_text_color(status_, lv_color_white(), 0);
#if LV_FONT_MONTSERRAT_18
    lv_obj_set_style_text_font(status_, &lv_font_montserrat_18, 0);
#endif
    lv_label_set_text(status_, "Touch the screen to inspect its coordinates.");
    lv_obj_align(status_, LV_ALIGN_TOP_LEFT, 36, 84);

    // Full-intensity primaries reveal swapped RGB channels on the panel.
    const unsigned colors[] = {0xff0000, 0x00ff00, 0x0000ff};
    for (int i = 0; i < 3; ++i) {
        auto* patch = lv_obj_create(screen);
        lv_obj_remove_style_all(patch);
        lv_obj_set_size(patch, 48, 48);
        lv_obj_set_pos(patch, 36 + 64 * i, 140);
        lv_obj_set_style_bg_color(patch, lv_color_hex(colors[i]), 0);
        lv_obj_set_style_bg_opa(patch, LV_OPA_COVER, 0);
        lv_obj_remove_flag(patch, LV_OBJ_FLAG_CLICKABLE);
    }
    // Numbered corners expose flips and quarter-turns on a physically mounted panel.
    struct Corner {
        lv_align_t alignment;
        int x;
        int y;
        const char* label;
    };
    constexpr Corner corners[] = {
        {LV_ALIGN_TOP_LEFT, 5, 4, "1"},
        {LV_ALIGN_TOP_RIGHT, -5, 4, "2"},
        {LV_ALIGN_BOTTOM_RIGHT, -5, -4, "3"},
        {LV_ALIGN_BOTTOM_LEFT, 5, -4, "4"},
    };
    for (const auto& corner : corners) {
        auto* marker = lv_label_create(screen);
        lv_label_set_text_static(marker, corner.label);
        lv_obj_set_style_text_color(marker, lv_color_white(), 0);
        lv_obj_align(marker, corner.alignment, corner.x, corner.y);
    }
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(screen, onTouch, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(screen, onTouch, LV_EVENT_PRESSING, this);
}

void DisplayTest::onTouch(lv_event_t* event) {
    auto& self = *static_cast<DisplayTest*>(lv_event_get_user_data(event));
    auto* input = lv_indev_active();
    if (!input) return;
    lv_point_t point{};
    lv_indev_get_point(input, &point);
    if (lv_event_get_code(event) == LV_EVENT_PRESSED) {
        ++self.sample_.presses;
    } else if (point.x == self.sample_.point.x && point.y == self.sample_.point.y) {
        return;
    }
    self.sample_.point = point;
    lv_label_set_text_fmt(self.status_, "Touch %u   x %d   y %d",
                          self.sample_.presses, (int)self.sample_.point.x, (int)self.sample_.point.y);
}
}
