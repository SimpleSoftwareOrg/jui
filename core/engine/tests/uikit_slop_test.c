#include "ctest/ctest.h"
#include "smooth.h"

enum {
    release_us = 16667,
    steps_most = 10,
    from_place = 600,
    start_offset = 300
};

typedef struct {
    uint32_t count;
    double finger[steps_most];
    double list[steps_most];
} Path;

static const Path paths[] = {
    {8, {1, 3, 6, 9, 10, 11, 12, 13}, {0, 0, 0, 0, 0, 1, 2, 3}},
    {5, {3, 6, 9, 12, 15}, {0, 0, 0, 2, 5}},
    {10, {12, 24, 36, 48, 60, 48, 36, 24, 12, 0}, {2, 14, 26, 38, 50, 38, 26, 14, 2, -10}},
    {3, {16.6667, 33.3333, 50}, {6.6667, 23.3333, 40}},
    {1, {25}, {15}},
};

static double shown_at(void) {
    jui_engine_frame(&smooth_engine);
    const JuiScroll *scroll = &smooth_engine.frame.scrolls[0];
    return (double)scroll->offset + (double)scroll->fine / (double)jui_pointer_unit / (double)smooth_scale;
}

static void move_finger(uint32_t phase, double way, uint64_t now) {
    smooth_touch(phase, (int32_t)(((double)from_place - way) * (double)(scale_three * jui_pointer_unit) + 0.5), now);
}

static void check_path(ctest_t *test, const Path *path, double sign, uint64_t now) {
    move_finger(records_pointer_down, 0.0, now);
    double before = shown_at();
    for (uint32_t i = 0; i < path->count; i++) {
        now += release_us;
        move_finger(records_pointer_move, sign * path->finger[i], now);
        kit_tick(&smooth_engine, now);
        CHECK(test, smooth_size((shown_at() - before) * sign - path->list[i]) <= 0.34);
    }
}

static void a_list_waits_for_ten_points_and_never_makes_them_up(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        smooth_page(scale_three);
        kit_scroll(&smooth_engine, 500, 900, start_offset);
        check_path(test, &paths[i], 1.0, start_time);
        smooth_page(scale_three);
        kit_scroll(&smooth_engine, 500, 900, start_offset);
        check_path(test, &paths[i], -1.0, start_time);
    }
}

static void a_caught_glide_stands_and_waits_for_ten_points_again(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof paths / sizeof paths[0]; i++) {
        smooth_page(scale_three);
        uint64_t now = smooth_flick(start_time, scale_three) + 3u * release_us;
        kit_tick(&smooth_engine, now);
        CHECK(test, smooth_engine.drag.gliding);
        check_path(test, &paths[i], 1.0, now);
        CHECK(test, !smooth_engine.press.armed);
    }
}

static void a_finger_that_catches_a_glide_and_lifts_leaves_it_there(ctest_t *test) {
    smooth_page(scale_three);
    uint64_t now = smooth_flick(start_time, scale_three) + 3u * release_us;
    kit_tick(&smooth_engine, now);
    move_finger(records_pointer_down, 0.0, now);
    double caught = shown_at();
    move_finger(records_pointer_move, 9.0, now + release_us);
    move_finger(records_pointer_up, 9.0, now + release_us);
    kit_tick(&smooth_engine, now + 3u * release_us);
    CHECK(test, smooth_size(shown_at() - caught) <= 1.0 && !smooth_engine.drag.gliding);
}

CTEST_SUITE("uikit_slop",
           { "a_list_waits_for_ten_points_and_never_makes_them_up", a_list_waits_for_ten_points_and_never_makes_them_up },
           { "a_caught_glide_stands_and_waits_for_ten_points_again", a_caught_glide_stands_and_waits_for_ten_points_again },
           { "a_finger_that_catches_a_glide_and_lifts_leaves_it_there", a_finger_that_catches_a_glide_and_lifts_leaves_it_there })
