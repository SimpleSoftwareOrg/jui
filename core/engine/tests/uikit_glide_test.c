#include "ctest/ctest.h"
#include "smooth.h"

enum {
    release_us = 16667,
    far_rows = 20000,
    gap_ms = 150,
    frames_most = 400,
    us_per_ms = 1000,
    strokes_most = 12,
    full_gain = 1000,
    touch_us = 8333
};

enum { in_silence, told_in_place, trembling };

typedef struct {
    double after_ms;
    double way;
} Place;

typedef struct {
    double step;
    uint32_t moves;
    double ways[strokes_most];
} Series;

static double shown_at(void) {
    jui_engine_frame(&smooth_engine);
    const JuiScroll *scroll = &smooth_engine.frame.scrolls[0];
    return (double)scroll->offset + (double)scroll->fine / (double)jui_pointer_unit / (double)smooth_scale;
}

static void long_page(void) {
    smooth_page(scale_three);
    (void)kit_data_length(&smooth_engine, "/items", far_rows);
    jui_engine_frame(&smooth_engine);
}

static uint64_t stroke(uint64_t now, double step, uint32_t moves) {
    double place = 700.0;
    smooth_touch(records_pointer_down, (int32_t)(place * (double)scale_three) * jui_pointer_unit, now);
    for (uint32_t i = 1; i <= moves; i++) {
        now += release_us;
        place -= step;
        smooth_touch(records_pointer_move, (int32_t)(place * (double)(scale_three * jui_pointer_unit)), now);
        kit_tick(&smooth_engine, now);
    }
    smooth_touch(records_pointer_up, (int32_t)(place * (double)(scale_three * jui_pointer_unit)), now);
    return now;
}

static double way_until_rest(uint64_t now) {
    double from = shown_at();
    for (uint32_t i = 0; i < frames_most && smooth_engine.drag.gliding; i++) {
        now += release_us;
        kit_tick(&smooth_engine, now);
    }
    return shown_at() - from;
}

static double most_apart(uint64_t lift, const Place *places, uint32_t count) {
    double from = shown_at();
    double most = 0.0;
    for (uint32_t i = 0; i < count; i++) {
        kit_tick(&smooth_engine, lift + (uint64_t)(places[i].after_ms * (double)us_per_ms));
        double apart = smooth_size(shown_at() - from - places[i].way);
        most = apart > most ? apart : most;
    }
    return most;
}

static void a_glide_is_where_uikit_has_it(ctest_t *test) {
    static const Place once[] = {{12.06, 47.33}, {62.06, 233.0}, {112.06, 400.67}, {162.06, 552.67},
                                 {212.06, 690.33}, {262.06, 814.67}, {312.06, 927.0}, {412.06, 1121.0}};
    static const Place again[] = {{9.01, 320.67}, {25.68, 893.67}, {42.34, 1448.0}, {59.01, 1984.33},
                                  {75.68, 2503.0}, {92.34, 3004.33}, {125.68, 3958.67}};
    long_page();
    CHECK(test, most_apart(stroke(start_time, 66.6667, 4), once, sizeof once / sizeof once[0]) <= 1.5);
    long_page();
    uint64_t now = start_time;
    for (uint32_t i = 0; i < 10; i++) {
        now = stroke(now, 40.0, 5) + (i < 9 ? gap_ms * us_per_ms : 0);
    }
    CHECK(test, most_apart(now, again, sizeof again / sizeof again[0]) <= 3.0);
}

static void check_series(ctest_t *test, const Series *series) {
    for (uint32_t count = 1; count <= strokes_most; count++) {
        long_page();
        uint64_t now = start_time;
        for (uint32_t i = 1; i < count; i++) {
            now = stroke(now, series->step, series->moves) + gap_ms * us_per_ms;
        }
        double wanted = series->ways[count - 1];
        double way = way_until_rest(stroke(now, series->step, series->moves));
        CHECK(test, smooth_size(way - wanted) <= 1.0 + wanted / 1000.0);
    }
}

static void each_glide_of_a_series_goes_as_far_as_in_uikit(ctest_t *test) {
    static const Series all[] = {
        {50.0, 1, {1493.67, 1493.67, 1493.67, 1742.33, 2115.67, 2613.67, 3236.0, 3982.67, 4854.0, 5849.67, 6969.67, 8214.33}},
        {40.0, 5, {1193.67, 1193.67, 1193.67, 2139.0, 3556.67, 5446.67, 7809.33, 10644.67, 13952.67, 17733.0, 19101.0, 19101.0}},
        {42.1053, 9, {1257.0, 1257.0, 1257.0, 2388.0, 4085.0, 6347.33, 9175.33, 12569.0, 16528.33, 20110.33, 20110.33, 20110.33}},
    };
    for (uint32_t i = 0; i < sizeof all / sizeof all[0]; i++) {
        check_series(test, &all[i]);
    }
}

static uint32_t rest_after(double step, uint32_t moves) {
    long_page();
    uint64_t lift = stroke(start_time, step, moves);
    uint64_t now = lift;
    while (smooth_engine.drag.gliding && now < lift + (uint64_t)us_per_sec * 5) {
        now += us_per_ms;
        kit_tick(&smooth_engine, now);
    }
    return (uint32_t)((now - lift) / us_per_ms);
}

static void a_glide_rests_when_uikit_says(ctest_t *test) {
    uint32_t two = rest_after(33.3333, 5);
    uint32_t eight = rest_after(133.3333, 4);
    CHECK(test, two >= 2640 && two <= 2760);
    CHECK(test, eight >= 3330 && eight <= 3450);
}

static void a_slow_finger_leaves_no_glide(ctest_t *test) {
    long_page();
    (void)stroke(start_time, 4.1667, 12);
    CHECK(test, !smooth_engine.drag.gliding);
    (void)stroke(start_time + us_per_sec, 5.0, 12);
    CHECK(test, smooth_engine.drag.gliding && smooth_engine.drag.gain == full_gain);
}

static void flick_then_rest(uint32_t rest_us, uint32_t way_of_rest) {
    static const double places[] = {700.0, 680.0, 660.0, 640.0, 620.0};
    double unit = (double)(scale_three * jui_pointer_unit);
    uint64_t now = start_time;
    smooth_touch(records_pointer_down, (int32_t)(places[0] * unit), now);
    for (uint32_t i = 1; i < sizeof places / sizeof places[0]; i++) {
        now += touch_us;
        smooth_touch(records_pointer_move, (int32_t)(places[i] * unit), now);
    }
    double last = places[4];
    for (uint32_t i = 1; way_of_rest != in_silence && i * touch_us < rest_us; i++) {
        last = places[4] + (way_of_rest == trembling && i % 2 == 1 ? 1.0 : 0.0);
        smooth_touch(records_pointer_move, (int32_t)(last * unit), now + (uint64_t)i * touch_us);
    }
    smooth_touch(records_pointer_up, (int32_t)(last * unit), now + rest_us);
}

static uint32_t speed_after_rest(uint32_t rest_us, uint32_t way_of_rest) {
    long_page();
    flick_then_rest(rest_us, way_of_rest);
    return smooth_engine.drag.gliding ? smooth_engine.drag.velocity : 0;
}

static void a_finger_that_rests_leaves_no_glide_told_or_not(ctest_t *test) {
    static const uint32_t rests_ms[] = {50, 100, 300};
    for (uint32_t i = 0; i < sizeof rests_ms / sizeof rests_ms[0]; i++) {
        for (uint32_t way = in_silence; way <= trembling; way++) {
            CHECK_EQ_U64(test, speed_after_rest(rests_ms[i] * us_per_ms, way), 0);
        }
    }
}

static void a_move_in_place_before_the_lift_keeps_the_flick(ctest_t *test) {
    uint32_t flick = speed_after_rest(touch_us / 2, in_silence);
    CHECK(test, flick > 2390 && flick < 2410);
    for (uint32_t rest_us = touch_us + 1; rest_us < 60u * us_per_ms; rest_us += us_per_ms) {
        CHECK_EQ_U64(test, speed_after_rest(rest_us, told_in_place), speed_after_rest(rest_us, in_silence));
    }
    CHECK(test, speed_after_rest(touch_us + touch_us / 2, told_in_place) * 20u >= flick * 19u - 20u);
}

static bool stands_still(void) {
    return !smooth_engine.drag.gliding && !smooth_engine.drag.springing && smooth_engine.drag.over == 0 && smooth_engine.drag.fine == 0;
}

static void a_change_of_the_feel_ends_the_glide(ctest_t *test) {
    static const uint32_t feels[] = {records_scroll_ios, records_scroll_android, records_scroll_desktop};
    for (uint32_t pair = 0; pair < 9; pair++) {
        long_page();
        kit_preferences(&smooth_engine, records_motion_full, feels[pair / 3]);
        uint64_t lift = smooth_flick(start_time, smooth_scale);
        bool glides = smooth_engine.drag.gliding;
        kit_tick(&smooth_engine, lift + release_us);
        double way = shown_at();
        kit_preferences(&smooth_engine, records_motion_full, feels[pair % 3]);
        CHECK(test, glides == (feels[pair / 3] != records_scroll_desktop));
        CHECK(test, smooth_engine.drag.gliding == (glides && pair / 3 == pair % 3));
        CHECK(test, smooth_size(shown_at() - way) <= 1.0);
        (void)way_until_rest(lift + release_us);
        CHECK(test, stands_still());
    }
}

static void a_change_of_the_feel_ends_the_bounce(ctest_t *test) {
    long_page();
    uint64_t lift = stroke(start_time, -40.0, 5);
    kit_tick(&smooth_engine, lift + release_us);
    CHECK(test, smooth_engine.drag.springing && smooth_engine.drag.over < 0);
    kit_preferences(&smooth_engine, records_motion_full, records_scroll_android);
    CHECK(test, stands_still() && shown_at() == 0.0);
}

static uint32_t speed_of_feel(uint32_t feel, uint32_t way_of_rest) {
    long_page();
    kit_preferences(&smooth_engine, records_motion_full, feel);
    flick_then_rest(30u * us_per_ms, way_of_rest);
    return smooth_engine.drag.velocity;
}

static void only_ios_drops_a_move_in_place(ctest_t *test) {
    CHECK_EQ_U64(test, speed_of_feel(records_scroll_ios, told_in_place), speed_of_feel(records_scroll_ios, in_silence));
    CHECK(test, speed_of_feel(records_scroll_android, in_silence) > 2300 && speed_of_feel(records_scroll_android, told_in_place) < 1200);
    CHECK(test, speed_of_feel(records_scroll_desktop, in_silence) > 2300 && speed_of_feel(records_scroll_desktop, told_in_place) < 1200);
}

static uint32_t speed_of_last_steps(const double *steps, uint32_t count, uint32_t step_us) {
    double unit = (double)(scale_three * jui_pointer_unit);
    double place = 700.0;
    long_page();
    uint64_t now = start_time;
    smooth_touch(records_pointer_down, (int32_t)(place * unit), now);
    for (uint32_t i = 0; i < 30 + count; i++) {
        now += step_us;
        place -= i < 30 ? steps[0] : steps[i - 30];
        smooth_touch(records_pointer_move, (int32_t)(place * unit), now);
    }
    smooth_touch(records_pointer_up, (int32_t)(place * unit), now + us_per_ms);
    return smooth_engine.drag.gliding ? smooth_engine.drag.velocity : 0;
}

static void a_move_of_less_than_a_point_counts(ctest_t *test) {
    static const double slowing[] = {3.0, 0.9, 0.9};
    static const double slow[] = {0.9, 0.9, 0.9};
    static const double lets_go[] = {3.0, 0.25, 0.25};
    uint32_t slowed = speed_of_last_steps(slowing, 3, 3u * us_per_ms);
    uint32_t steady = speed_of_last_steps(slow, 3, 3u * us_per_ms);
    CHECK(test, slowed > 690 && slowed < 750);
    CHECK(test, steady > 290 && steady < 315);
    CHECK_EQ_U64(test, speed_of_last_steps(lets_go, 3, touch_us), 0);
}

CTEST_SUITE("uikit_glide",
           { "only_ios_drops_a_move_in_place", only_ios_drops_a_move_in_place },
           { "a_move_of_less_than_a_point_counts", a_move_of_less_than_a_point_counts },
           { "a_finger_that_rests_leaves_no_glide_told_or_not", a_finger_that_rests_leaves_no_glide_told_or_not },
           { "a_move_in_place_before_the_lift_keeps_the_flick", a_move_in_place_before_the_lift_keeps_the_flick },
           { "a_change_of_the_feel_ends_the_glide", a_change_of_the_feel_ends_the_glide },
           { "a_change_of_the_feel_ends_the_bounce", a_change_of_the_feel_ends_the_bounce },
           { "a_glide_is_where_uikit_has_it", a_glide_is_where_uikit_has_it },
           { "each_glide_of_a_series_goes_as_far_as_in_uikit", each_glide_of_a_series_goes_as_far_as_in_uikit },
           { "a_glide_rests_when_uikit_says", a_glide_rests_when_uikit_says },
           { "a_slow_finger_leaves_no_glide", a_slow_finger_leaves_no_glide })
