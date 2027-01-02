#include <string.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "smooth.h"

enum { new_rows = 40, past_all = INT32_MAX, ios_slop = 10 };

static void a_finger_that_catches_a_glide_holds_the_picture(ctest_t *test) {
    for (uint32_t scale = 2; scale <= scale_three; scale++) {
        uint64_t now = smooth_fine_glide(scale, 0);
        CHECK(test, smooth_fine() != 0);
        double caught = smooth_card(0.0, false);
        int32_t place = 500 * (int32_t)scale * jui_pointer_unit + 41;
        smooth_touch(records_pointer_down, place, now);
        for (uint32_t i = 0; i < 4; i++) {
            now = smooth_show(now);
            CHECK(test, smooth_card(caught, true) == caught);
            smooth_touch(records_pointer_move, place, now);
        }
        smooth_touch(records_pointer_move, place - (4 + ios_slop * (int32_t)scale) * jui_pointer_unit, now);
        now = smooth_show(now);
        CHECK(test, smooth_card(caught, true) == caught - 4.0);
    }
}

static void a_finger_on_the_bar_of_a_glide_holds_the_picture(ctest_t *test) {
    uint64_t now = smooth_fine_glide(scale_three, 0);
    CHECK(test, smooth_fine() != 0);
    double caught = smooth_card(0.0, false);
    CHECK(test, smooth_press_bar(now));
    for (uint32_t i = 0; i < 4; i++) {
        now = smooth_show(now);
        CHECK(test, smooth_card(caught, true) == caught);
    }
}

static void rows_that_come_above_leave_the_picture_under_the_finger(ctest_t *test) {
    smooth_page(scale_three);
    uint64_t now = start_time;
    for (uint32_t i = 0; i < 2; i++) {
        kit_scroll(&smooth_engine, 500, 900, 300);
        now = smooth_show(now);
    }
    int32_t place = 1500 * jui_pointer_unit;
    smooth_touch(records_pointer_down, place, now);
    now = smooth_show(now);
    place -= 40 * jui_pointer_unit;
    smooth_touch(records_pointer_move, place, now);
    now = smooth_show(now);
    double held = smooth_card(0.0, false);
    CHECK(test, smooth_fine() != 0);
    uint32_t before = smooth_engine.frame.scrolls[0].offset;
    smooth_rows(first_id - new_rows, row_total + new_rows);
    now = smooth_show(now);
    CHECK(test, smooth_engine.frame.scrolls[0].offset > before);
    CHECK(test, smooth_card(held, true) == held);
    smooth_touch(records_pointer_move, place - jui_pointer_unit, now);
    now = smooth_show(now);
    CHECK(test, smooth_card(held, true) == held - 1.0);
}

static void a_place_past_every_screen_stops_at_its_edge(ctest_t *test) {
    smooth_page(scale_three);
    uint64_t now = start_time;
    smooth_touch(records_pointer_down, drag_start_dev * jui_pointer_unit, now);
    now = smooth_show(now);
    smooth_touch(records_pointer_move, -past_all, now);
    now = smooth_show(now);
    const JuiScroll *scroll = &smooth_engine.frame.scrolls[0];
    CHECK_EQ_U64(test, scroll->offset, drag_start_dev / scale_three - ios_slop);
    CHECK_EQ_I64(test, smooth_fine(), 0);
    smooth_touch(records_pointer_move, past_all, now);
    now = smooth_show(now);
    CHECK_EQ_U64(test, scroll->offset, 0);
    CHECK(test, scroll->over < 0 && scroll->over >= -view_css_height);
    smooth_touch(records_pointer_move, -past_all, now);
    (void)smooth_show(now);
    CHECK_EQ_U64(test, scroll->offset, drag_start_dev / scale_three - ios_slop);
}

static uint32_t speed_with(uint32_t profile, int32_t made_up) {
    static const int32_t touches[] = {1500, 1480, 1450, 1350, 1330, 1310};
    smooth_page(scale_three);
    kit_preferences(&smooth_engine, records_motion_full, profile);
    smooth_touch(records_pointer_down, touches[0] * jui_pointer_unit, start_time);
    for (uint32_t i = 1; i < sizeof touches / sizeof touches[0]; i++) {
        uint64_t now = start_time + i * 16667u;
        RecordsPointer between = {.phase = records_pointer_move, .pos_x = 585 * jui_pointer_unit, .pos_y = (touches[i - 1] + touches[i]) * jui_pointer_unit / 2,
                                  .delta_y = -1, .buttons = (uint32_t)records_button_touch | 1u, .time = now - 9000};
        for (int32_t part = 0; part < made_up; part++) {
            smooth_pointer(&between);
        }
        smooth_touch(records_pointer_move, touches[i] * jui_pointer_unit, now);
    }
    smooth_touch(records_pointer_up, touches[5] * jui_pointer_unit, start_time + 5 * 16667 + 4500);
    return smooth_engine.drag.velocity;
}

static void a_place_made_up_between_two_touches_has_no_ios_speed(ctest_t *test) {
    CHECK_EQ_U64(test, speed_with(records_scroll_ios, 1), speed_with(records_scroll_ios, 0));
    CHECK(test, speed_with(records_scroll_ios, 0) > 1350 && speed_with(records_scroll_ios, 0) < 1370);
    CHECK(test, speed_with(records_scroll_android, 1) != speed_with(records_scroll_android, 0));
}

static void check_rest(ctest_t *test, uint32_t profile, uint32_t motion) {
    for (uint32_t dev = 1; dev <= 2; dev++) {
        smooth_page(scale_three);
        kit_preferences(&smooth_engine, motion, profile);
        uint64_t now = smooth_begin(start_time, drag_start_dev, 120);
        now = smooth_show(now);
        int32_t place = (drag_start_dev - 120 - (int32_t)dev) * jui_pointer_unit;
        smooth_touch(records_pointer_move, place, now);
        now = smooth_show(now);
        CHECK_EQ_I64(test, smooth_fine(), dev);
        double held = smooth_card(0.0, false);
        smooth_touch(records_pointer_up, place, now + us_per_sec);
        (void)smooth_show(now + us_per_sec);
        CHECK_EQ_I64(test, smooth_fine(), 0);
        CHECK(test, smooth_card(held, true) == held - 3.0 + dev);
    }
}

static void a_finger_that_lifts_leaves_whole_pixels_and_no_step_back(ctest_t *test) {
    check_rest(test, records_scroll_ios, records_motion_full);
    check_rest(test, records_scroll_ios, records_motion_reduced);
    check_rest(test, records_scroll_android, records_motion_full);
    check_rest(test, records_scroll_desktop, records_motion_full);
}

static void check_whole(ctest_t *test, uint64_t time) {
    (void)smooth_show(time);
    double top = smooth_card(0.0, false);
    CHECK_EQ_I64(test, smooth_fine(), 0);
    CHECK(test, top >= 0.0 && smooth_part(top) == 0.0);
}

static void what_ends_a_glide_leaves_whole_pixels(ctest_t *test) {
    uint64_t now = smooth_fine_glide(scale_three, 0);
    CHECK(test, smooth_fine() != 0);
    smooth_viewport(1);
    check_whole(test, now);
    now = smooth_fine_glide(scale_three, 0);
    CHECK(test, smooth_press_bar(now + 16000));
    now = smooth_show(now + 16000 + jui_scroll_bar_hold_us);
    CHECK(test, smooth_engine.drag.thumb);
    check_whole(test, now);
}

CTEST_SUITE("smooth_finger",
           { "a_place_made_up_between_two_touches_has_no_ios_speed", a_place_made_up_between_two_touches_has_no_ios_speed },
            { "a_finger_that_catches_a_glide_holds_the_picture", a_finger_that_catches_a_glide_holds_the_picture },
            { "a_finger_on_the_bar_of_a_glide_holds_the_picture", a_finger_on_the_bar_of_a_glide_holds_the_picture },
            { "rows_that_come_above_leave_the_picture_under_the_finger", rows_that_come_above_leave_the_picture_under_the_finger },
            { "a_place_past_every_screen_stops_at_its_edge", a_place_past_every_screen_stops_at_its_edge },
            { "a_finger_that_lifts_leaves_whole_pixels_and_no_step_back", a_finger_that_lifts_leaves_whole_pixels_and_no_step_back },
            { "what_ends_a_glide_leaves_whole_pixels", what_ends_a_glide_leaves_whole_pixels })
