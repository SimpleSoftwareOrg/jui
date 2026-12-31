#include <string.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "smooth.h"

enum { new_rows = 40, past_all = INT32_MAX };

static void send_thumb_down(ctest_t *test, uint64_t time) {
    double bar_top = 0.0;
    double bar_height = 0.0;
    CHECK(test, smooth_bar(&bar_top, &bar_height));
    RecordsPointer src = {.phase = records_pointer_down, .pos_x = (int32_t)(view_css_width * smooth_scale - 10) * jui_pointer_unit,
                          .pos_y = (int32_t)(bar_top + bar_height / 2.0) * jui_pointer_unit,
                          .buttons = (uint32_t)records_button_touch | 1u, .time = time};
    smooth_pointer(&src);
}

static uint64_t fine_glide(uint32_t scale) {
    smooth_page(scale);
    uint64_t release = smooth_flick(start_time, scale);
    uint64_t now = release;
    for (uint32_t i = 1; i < 40 && smooth_fine() == 0; i++) {
        now = release + (uint64_t)i * 15900u;
        kit_tick(&smooth_engine, now);
        smooth_draw();
    }
    return now;
}

static void a_finger_that_catches_a_glide_holds_the_picture(ctest_t *test) {
    for (uint32_t scale = 2; scale <= scale_three; scale++) {
        uint64_t now = fine_glide(scale);
        CHECK(test, smooth_fine() != 0);
        double caught = smooth_card(0.0, false);
        int32_t place = 500 * (int32_t)scale * jui_pointer_unit + 41;
        smooth_touch(records_pointer_down, place, now);
        for (uint32_t i = 0; i < 4; i++) {
            now = smooth_show(now);
            CHECK(test, smooth_card(caught, true) == caught);
            smooth_touch(records_pointer_move, place, now);
        }
        smooth_touch(records_pointer_move, place - 4 * jui_pointer_unit, now);
        now = smooth_show(now);
        CHECK(test, smooth_card(caught, true) == caught - 4.0);
    }
}

static void a_finger_on_the_bar_of_a_glide_holds_the_picture(ctest_t *test) {
    uint64_t now = fine_glide(scale_three);
    CHECK(test, smooth_fine() != 0);
    double caught = smooth_card(0.0, false);
    send_thumb_down(test, now);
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
    CHECK_EQ_U64(test, scroll->offset, drag_start_dev / scale_three);
    CHECK_EQ_I64(test, smooth_fine(), 0);
    smooth_touch(records_pointer_move, past_all, now);
    now = smooth_show(now);
    CHECK_EQ_U64(test, scroll->offset, 0);
    CHECK_EQ_I64(test, smooth_fine(), 0);
    smooth_touch(records_pointer_move, -past_all, now);
    (void)smooth_show(now);
    CHECK_EQ_U64(test, scroll->offset, drag_start_dev / scale_three);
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
    uint64_t now = fine_glide(scale_three);
    CHECK(test, smooth_fine() != 0);
    smooth_viewport(1);
    check_whole(test, now);
    now = fine_glide(scale_three);
    send_thumb_down(test, now + 16000);
    now = smooth_show(now + 16000 + jui_scroll_bar_hold_us);
    CHECK(test, smooth_engine.drag.thumb);
    check_whole(test, now);
}

CTEST_SUITE("smooth_finger",
            { "a_finger_that_catches_a_glide_holds_the_picture", a_finger_that_catches_a_glide_holds_the_picture },
            { "a_finger_on_the_bar_of_a_glide_holds_the_picture", a_finger_on_the_bar_of_a_glide_holds_the_picture },
            { "rows_that_come_above_leave_the_picture_under_the_finger", rows_that_come_above_leave_the_picture_under_the_finger },
            { "a_place_past_every_screen_stops_at_its_edge", a_place_past_every_screen_stops_at_its_edge },
            { "a_finger_that_lifts_leaves_whole_pixels_and_no_step_back", a_finger_that_lifts_leaves_whole_pixels_and_no_step_back },
            { "what_ends_a_glide_leaves_whole_pixels", what_ends_a_glide_leaves_whole_pixels })
