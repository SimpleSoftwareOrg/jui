#include "ctest/ctest.h"
#include "core/scroll/scroll.h"

enum {
    start_time = 5000000,
    move_time = 8000,
    start_place = 700,
    most_parts = 6,
    thumb_roll = 4,
    touch_count = 4,
    us_per_ms = 1000
};

typedef struct {
    uint32_t time;
    uint32_t place;
} Told;

typedef struct {
    double time;
    double place;
} Touch;

typedef struct {
    Touch touches[touch_count];
    double lift;
    double speed;
} Finger;

static const Finger fingers[] = {
    {{{0.0, 578.0}, {8.333, 553.0}, {-1.0, 0.0}}, 16.667, 3.0},
    {{{16.667, 611.3333}, {33.333, 478.0}, {50.0, 344.6667}, {66.667, 211.3333}}, 83.333, 8.0},
    {{{183.333, 465.5}, {200.0, 457.1667}, {216.667, 448.8333}, {233.333, 398.8333}}, 250.0, 0.625},
    {{{183.333, 465.5}, {200.0, 457.1667}, {216.667, 407.1667}, {233.333, 398.8333}}, 250.0, 1.375},
    {{{183.333, 465.5}, {200.0, 415.5}, {216.667, 407.1667}, {233.333, 398.8333}}, 250.0, 2.0},
    {{{75.0, 480.0833}, {91.667, 471.75}, {108.333, 442.5833}, {116.667, 438.4167}}, 125.0, 0.9375},
    {{{58.333, 444.6667}, {75.0, 378.0}, {91.667, 328.0}, {100.0, 311.3333}}, 108.333, 3.55},
    {{{75.0, 346.3333}, {83.333, 329.6667}, {91.667, 321.3333}, {100.0, 321.3333}}, 108.333, 1.55},
    {{{66.667, 411.3333}, {75.0, 378.0}, {83.333, 344.6667}, {91.667, 344.6667}}, 100.0, 3.8},
    {{{75.0, 378.0}, {83.333, 344.6667}, {91.667, 344.6667}, {100.0, 344.6667}}, 108.333, 0.0},
    {{{91.667, 494.6667}, {100.0, 478.0}, {108.333, 494.6667}, {116.667, 511.3333}}, 125.0, 0.4},
    {{{91.667, 440.57}, {100.0, 411.33}, {108.333, 391.33}, {116.667, 354.635}}, 125.0, 3.16545},
    {{{75.0, 504.16}, {91.667, 444.035}, {108.333, 408.655}, {116.667, 397.58}}, 125.0, 2.97393},
    {{{150.0, 465.5}, {166.667, 461.3333}, {183.333, 457.1667}, {200.0, 453.0}}, 216.667, 0.0},
    {{{150.0, 463.0}, {166.667, 458.0}, {183.333, 453.0}, {200.0, 448.0}}, 216.667, 0.3},
};

static JuiVelocity velocity;

static void place_at(uint64_t time, uint32_t place) {
    jui_velocity_add(&velocity, time, place * jui_velocity_sub);
}

static uint64_t steady_drag(int32_t speed, uint32_t moves) {
    jui_velocity_clear(&velocity);
    uint64_t time = start_time;
    for (uint32_t i = 0; i <= moves; i++) {
        time = start_time + (uint64_t)i * move_time;
        int64_t travelled = (int64_t)speed * (int64_t)(i * move_time) / 1000000;
        place_at(time, (uint32_t)(start_place + travelled));
    }
    return time;
}

static bool near(int64_t value, int64_t wanted, int64_t slack) {
    return value >= wanted - slack && value <= wanted + slack;
}

static bool close_to(uint64_t value, uint64_t wanted, uint64_t slack) {
    return value + slack >= wanted && value <= wanted + slack;
}

static void a_steady_drag_reads_its_speed(ctest_t *test) {
    uint64_t now = steady_drag(-2000, 12);
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, now), -2000);
    now = steady_drag(500, 6);
    CHECK(test, near(jui_velocity_estimate(&velocity, now), 500, 5));
}

static void two_samples_give_their_slope(ctest_t *test) {
    uint64_t now = steady_drag(-1000, 1);
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, now), -1000);
    now = steady_drag(-1000, 0);
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, now), 0);
}

static void an_accelerating_drag_reads_the_latest_speed(ctest_t *test) {
    jui_velocity_clear(&velocity);
    for (uint32_t i = 0; i <= 10; i++) {
        place_at(start_time + (uint64_t)i * move_time, 1000 - i * i * 2);
    }
    CHECK(test, near(jui_velocity_estimate(&velocity, start_time + 10 * move_time), -5000, 50));
}

static void a_pause_before_the_release_stops_the_fling(ctest_t *test) {
    uint64_t now = steady_drag(-2000, 12);
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, now + jui_velocity_stopped_us + 1), 0);
    place_at(now + jui_velocity_stopped_us + 1, 400);
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, now + jui_velocity_stopped_us + 1), 0);
}

static void old_samples_fall_out_of_the_window(ctest_t *test) {
    jui_velocity_clear(&velocity);
    for (uint32_t i = 0; i < 40; i++) {
        uint32_t place = i < 20 ? 1000 - i * 40 : 1000 - 19 * 40 - (i - 19) * 8;
        place_at(start_time + (uint64_t)i * move_time, place);
    }
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, start_time + 39 * move_time), -1000);
}

static const Told stopped[] = {{0, 40}, {8000, 52}, {16000, 140}, {32000, 140}};
static const Told slowing[] = {{0, 100}, {8000, 160}, {16000, 210}, {24000, 250}, {32000, 280}, {40000, 300}};
static const Told turning[] = {{0, 200}, {8000, 224}, {16000, 248}, {24000, 272}, {32000, 290}, {40000, 276}, {48000, 260}};
static const Told flick[] = {{0, 600}, {8000, 589}, {16000, 569}, {24000, 543}, {32000, 512}, {40000, 476}, {48000, 438}};

static int64_t told(const Told *path, uint32_t count, uint32_t parts, uint32_t rest) {
    jui_velocity_clear(&velocity);
    place_at(start_time, path[0].place);
    for (uint32_t i = 1; i < count; i++) {
        for (uint32_t part = 1; part <= parts; part++) {
            uint32_t time = path[i - 1].time + (path[i].time - path[i - 1].time) * part / parts;
            uint32_t place = (path[i - 1].place * (parts - part) + path[i].place * part) / parts;
            place_at(start_time + time, place);
        }
    }
    return jui_velocity_estimate(&velocity, start_time + path[count - 1].time + rest);
}

static int64_t then_at(uint32_t time, uint32_t place) {
    place_at(start_time + time, place);
    return jui_velocity_estimate(&velocity, start_time + time);
}

static void a_finger_that_stopped_is_not_thrown_back(ctest_t *test) {
    for (uint32_t parts = 1; parts <= most_parts; parts++) {
        CHECK_EQ_I64(test, told(stopped, sizeof stopped / sizeof stopped[0], parts, move_time), 0);
        for (uint32_t back = 0; back < thumb_roll; back++) {
            (void)told(stopped, sizeof stopped / sizeof stopped[0], parts, 0);
            CHECK_EQ_I64(test, then_at(40000, 140 - back), 0);
        }
    }
}

static void a_thumb_that_rolls_back_does_not_stop_a_flick(ctest_t *test) {
    int64_t plain = told(flick, sizeof flick / sizeof flick[0], 1, 0);
    for (uint32_t back = 1; back <= 3 * thumb_roll; back++) {
        (void)told(flick, sizeof flick / sizeof flick[0], 1, 0);
        int64_t rolled = then_at(49000, 438 + back);
        CHECK(test, rolled < 0);
        CHECK(test, back >= thumb_roll || near(rolled, plain, -plain / 20));
    }
}

static void a_finger_that_turned_goes_the_new_way(ctest_t *test) {
    for (uint32_t parts = 1; parts <= most_parts; parts++) {
        CHECK(test, told(turning, sizeof turning / sizeof turning[0], parts, 0) < -500);
    }
}

static void a_slowing_finger_and_a_flick_keep_their_speed(ctest_t *test) {
    CHECK_EQ_I64(test, told(slowing, sizeof slowing / sizeof slowing[0], 1, 0), 1875);
    CHECK_EQ_I64(test, told(flick, sizeof flick / sizeof flick[0], 1, 0), -5441);
}

static int64_t uikit_speed(const Finger *finger, double lift) {
    jui_velocity_clear(&velocity);
    for (uint32_t i = 0; i < touch_count && finger->touches[i].time >= 0.0; i++) {
        uint32_t place = (uint32_t)(finger->touches[i].place * (double)jui_velocity_sub + 0.5);
        jui_velocity_told(&velocity, start_time + (uint64_t)(finger->touches[i].time * (double)us_per_ms + 0.5), place);
    }
    return -jui_velocity_ios(&velocity, start_time + (uint64_t)(lift * (double)us_per_ms + 0.5));
}

static void the_ios_release_has_the_speed_that_uikit_tells(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof fingers / sizeof fingers[0]; i++) {
        CHECK(test, near(uikit_speed(&fingers[i], fingers[i].lift), (int64_t)(fingers[i].speed * (double)us_per_ms + 0.5), 7));
    }
}

static void touches_missed_before_the_lift_stop_an_ios_list(ctest_t *test) {
    static const Finger finger_120 = {{{0.0, 500.0}, {8.333, 480.0}, {16.667, 460.0}, {25.0, 440.0}}, 0.0, 0.0};
    static const Finger finger_60 = {{{0.0, 500.0}, {16.667, 480.0}, {33.333, 460.0}, {50.0, 440.0}}, 0.0, 0.0};
    static const Finger finger_slow = {{{0.0, 500.0}, {50.0, 480.0}, {100.0, 460.0}, {150.0, 440.0}}, 0.0, 0.0};
    CHECK(test, near(uikit_speed(&finger_120, 29.5), 2400, 10) && near(uikit_speed(&finger_120, 33.333), 2400, 10));
    CHECK(test, near(uikit_speed(&finger_120, 37.833), 2280, 10));
    CHECK_EQ_I64(test, uikit_speed(&finger_120, 46.2), 0);
    CHECK(test, near(uikit_speed(&finger_60, 54.5), 1200, 10) && near(uikit_speed(&finger_60, 66.667), 1200, 10));
    CHECK(test, near(uikit_speed(&finger_60, 71.2), 1140, 10));
    CHECK_EQ_I64(test, uikit_speed(&finger_60, 87.8), 0);
    CHECK(test, near(uikit_speed(&finger_slow, 154.5), 400, 10));
    CHECK_EQ_I64(test, uikit_speed(&finger_slow, 200.0), 0);
}

static void a_rest_cuts_off_what_was_before_it(ctest_t *test) {
    static const Finger last = {{{0.0, 500.0}, {8.333, 480.0}, {16.667, 460.0}, {77.0, 459.0}}, 0.0, 0.0};
    static const Finger middle = {{{0.0, 500.0}, {8.333, 480.0}, {77.0, 479.0}, {85.333, 478.0}}, 0.0, 0.0};
    CHECK_EQ_I64(test, uikit_speed(&last, 81.5), 0);
    CHECK_EQ_I64(test, uikit_speed(&middle, 90.0), 0);
}

static void a_move_that_goes_nowhere_is_no_move_for_ios(ctest_t *test) {
    static const Finger silent = {{{0.0, 500.0}, {8.333, 480.0}, {-1.0, 0.0}}, 0.0, 0.0};
    static const Finger resting = {{{0.0, 500.0}, {8.333, 480.0}, {16.667, 480.0}, {25.0, 480.0}}, 0.0, 0.0};
    for (uint32_t tenths = 250; tenths < 3000; tenths++) {
        double lift = (double)tenths / 10.0;
        CHECK_EQ_I64(test, uikit_speed(&resting, lift), uikit_speed(&silent, lift));
    }
}

static void no_touch_or_one_gives_no_ios_speed(ctest_t *test) {
    jui_velocity_clear(&velocity);
    CHECK_EQ_I64(test, jui_velocity_ios(&velocity, start_time), 0);
    place_at(start_time, start_place);
    CHECK_EQ_I64(test, jui_velocity_ios(&velocity, start_time), 0);
    place_at(start_time, start_place - 1);
    CHECK_EQ_I64(test, jui_velocity_ios(&velocity, start_time), 0);
}

static void the_android_spline_matches_overscroller(ctest_t *test) {
    JuiFling fling = jui_fling_spline(2000);
    CHECK(test, close_to(fling.duration, 924855, 500));
    CHECK(test, close_to(fling.distance, 647400, 500));
    CHECK(test, close_to(jui_fling_travel(fling, 100000), 191, 1));
    CHECK(test, close_to(jui_fling_travel(fling, 500000), 573, 1));
    CHECK_EQ_U64(test, jui_fling_travel(fling, fling.duration), 647);
    fling = jui_fling_spline(8000);
    CHECK(test, close_to(fling.duration, 2566558, 1000));
    CHECK(test, close_to(jui_fling_travel(fling, 1000000), 5497, 2));
    CHECK(test, close_to(jui_fling_spline(300).distance, 24020, 50));
}

static void no_speed_no_fling(ctest_t *test) {
    JuiFling fling = jui_fling_spline(0);
    CHECK_EQ_U64(test, fling.duration, 0);
    CHECK_EQ_U64(test, jui_fling_travel(fling, 1000), 0);
}

static void a_finger_slower_than_a_pixel_a_sample_has_its_speed(ctest_t *test) {
    jui_velocity_clear(&velocity);
    for (uint32_t i = 0; i <= 6; i++) {
        jui_velocity_add(&velocity, start_time + (uint64_t)i * 16000, 16000 - i * 8);
    }
    CHECK(test, near(jui_velocity_estimate(&velocity, start_time + 96000), -31, 1));
}

static void the_travel_only_grows(ctest_t *test) {
    JuiFling fling = jui_fling_spline(4000);
    uint64_t before = 0;
    bool growing = true;
    for (uint64_t time = 0; time <= fling.duration + 16000; time += 4000) {
        uint64_t travel = jui_fling_travel(fling, time);
        growing = growing && travel >= before;
        before = travel;
    }
    CHECK(test, growing);
}

CTEST_SUITE("scroll",
           { "a_steady_drag_reads_its_speed", a_steady_drag_reads_its_speed },
           { "two_samples_give_their_slope", two_samples_give_their_slope },
           { "an_accelerating_drag_reads_the_latest_speed", an_accelerating_drag_reads_the_latest_speed },
           { "a_pause_before_the_release_stops_the_fling", a_pause_before_the_release_stops_the_fling },
           { "old_samples_fall_out_of_the_window", old_samples_fall_out_of_the_window },
           { "a_finger_that_stopped_is_not_thrown_back", a_finger_that_stopped_is_not_thrown_back },
           { "a_thumb_that_rolls_back_does_not_stop_a_flick", a_thumb_that_rolls_back_does_not_stop_a_flick },
           { "a_finger_that_turned_goes_the_new_way", a_finger_that_turned_goes_the_new_way },
           { "a_slowing_finger_and_a_flick_keep_their_speed", a_slowing_finger_and_a_flick_keep_their_speed },
           { "the_ios_release_has_the_speed_that_uikit_tells", the_ios_release_has_the_speed_that_uikit_tells },
           { "touches_missed_before_the_lift_stop_an_ios_list", touches_missed_before_the_lift_stop_an_ios_list },
           { "a_rest_cuts_off_what_was_before_it", a_rest_cuts_off_what_was_before_it },
           { "a_move_that_goes_nowhere_is_no_move_for_ios", a_move_that_goes_nowhere_is_no_move_for_ios },
           { "no_touch_or_one_gives_no_ios_speed", no_touch_or_one_gives_no_ios_speed },
           { "the_android_spline_matches_overscroller", the_android_spline_matches_overscroller },
           { "no_speed_no_fling", no_speed_no_fling },
           { "a_finger_slower_than_a_pixel_a_sample_has_its_speed", a_finger_slower_than_a_pixel_a_sample_has_its_speed },
           { "the_travel_only_grows", the_travel_only_grows })
