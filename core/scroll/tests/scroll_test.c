#include "ctest/ctest.h"
#include "core/scroll/scroll.h"

enum {
    start_time = 5000000,
    move_time = 8000,
    start_place = 700
};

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
           { "the_android_spline_matches_overscroller", the_android_spline_matches_overscroller },
           { "no_speed_no_fling", no_speed_no_fling },
           { "the_travel_only_grows", the_travel_only_grows })
