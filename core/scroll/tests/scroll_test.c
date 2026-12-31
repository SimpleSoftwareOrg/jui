#include "ctest/ctest.h"
#include "core/scroll/scroll.h"

enum {
    start_time = 5000000,
    move_time = 8000,
    start_place = 700,
    most_parts = 6,
    thumb_roll = 4
};

typedef struct {
    uint32_t time;
    uint32_t place;
} Told;

static JuiVelocity velocity;

static uint64_t steady_drag(int32_t speed, uint32_t moves) {
    jui_velocity_clear(&velocity);
    uint64_t time = start_time;
    for (uint32_t i = 0; i <= moves; i++) {
        time = start_time + (uint64_t)i * move_time;
        int64_t travelled = (int64_t)speed * (int64_t)(i * move_time) / 1000000;
        jui_velocity_add(&velocity, time, (uint32_t)(start_place + travelled));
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
        jui_velocity_add(&velocity, start_time + (uint64_t)i * move_time, 1000 - i * i * 2);
    }
    CHECK(test, near(jui_velocity_estimate(&velocity, start_time + 10 * move_time), -5000, 50));
}

static void a_pause_before_the_release_stops_the_fling(ctest_t *test) {
    uint64_t now = steady_drag(-2000, 12);
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, now + jui_velocity_stopped_us + 1), 0);
    jui_velocity_add(&velocity, now + jui_velocity_stopped_us + 1, 400);
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, now + jui_velocity_stopped_us + 1), 0);
}

static void old_samples_fall_out_of_the_window(ctest_t *test) {
    jui_velocity_clear(&velocity);
    for (uint32_t i = 0; i < 40; i++) {
        uint32_t place = i < 20 ? 1000 - i * 40 : 1000 - 19 * 40 - (i - 19) * 8;
        jui_velocity_add(&velocity, start_time + (uint64_t)i * move_time, place);
    }
    CHECK_EQ_I64(test, jui_velocity_estimate(&velocity, start_time + 39 * move_time), -1000);
}

static const Told stopped[] = {{0, 40}, {8000, 52}, {16000, 140}, {32000, 140}};
static const Told slowing[] = {{0, 100}, {8000, 160}, {16000, 210}, {24000, 250}, {32000, 280}, {40000, 300}};
static const Told turning[] = {{0, 200}, {8000, 224}, {16000, 248}, {24000, 272}, {32000, 290}, {40000, 276}, {48000, 260}};
static const Told flick[] = {{0, 600}, {8000, 589}, {16000, 569}, {24000, 543}, {32000, 512}, {40000, 476}, {48000, 438}};

static int64_t told(const Told *path, uint32_t count, uint32_t parts, uint32_t rest) {
    jui_velocity_clear(&velocity);
    jui_velocity_add(&velocity, start_time, path[0].place);
    for (uint32_t i = 1; i < count; i++) {
        for (uint32_t part = 1; part <= parts; part++) {
            uint32_t time = path[i - 1].time + (path[i].time - path[i - 1].time) * part / parts;
            uint32_t place = (path[i - 1].place * (parts - part) + path[i].place * part) / parts;
            jui_velocity_add(&velocity, start_time + time, place);
        }
    }
    return jui_velocity_estimate(&velocity, start_time + path[count - 1].time + rest);
}

static int64_t then_at(uint32_t time, uint32_t place) {
    jui_velocity_add(&velocity, start_time + time, place);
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
    CHECK_EQ_U64(test, jui_fling_travel_milli(fling, 1000), 0);
}

static void sub_pixel_velocity_and_milli_fling(ctest_t *test) {
    jui_velocity_clear(&velocity);
    for (uint32_t i = 0; i <= 6; i++) {
        jui_velocity_add(&velocity, start_time + (uint64_t)i * 16000, 16000 - i * 8);
    }
    CHECK(test, near(jui_velocity_estimate_scaled(&velocity, start_time + 96000, jui_velocity_sub), -31, 2));
    JuiFling fling = jui_fling_spline(1000);
    uint64_t milli = jui_fling_travel_milli(fling, 50000);
    CHECK(test, milli % 1000 != 0);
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
           { "the_android_spline_matches_overscroller", the_android_spline_matches_overscroller },
           { "no_speed_no_fling", no_speed_no_fling },
           { "sub_pixel_velocity_and_milli_fling", sub_pixel_velocity_and_milli_fling },
           { "the_travel_only_grows", the_travel_only_grows })
