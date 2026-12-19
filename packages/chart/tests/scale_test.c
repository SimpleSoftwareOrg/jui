#include <stdint.h>

#include "ctest/ctest.h"
#include "packages/chart/src/parts.h"

enum { extent = 1000, plenty = 16 };

static bool same(ChartScale scale, int32_t low, int32_t high, int32_t step) {
    return scale.low == low && scale.high == high && scale.step == step;
}

static void ticks_land_on_one_two_five_steps(ctest_t *test) {
    CHECK(test, same(chart_scale_of(0, 330000), 0, 400000, 100000));
    CHECK(test, same(chart_scale_of(0, 150), 0, 150, 50));
    CHECK(test, same(chart_scale_of(12, 88), 0, 100, 20));
    CHECK(test, same(chart_scale_of(-7, 23), -10, 30, 10));
}

static void reversed_and_flat_ranges_still_make_a_scale(ctest_t *test) {
    CHECK(test, same(chart_scale_of(23, -7), -10, 30, 10));
    CHECK(test, same(chart_scale_of(5, 5), 5, 6, 1));
    CHECK(test, same(chart_scale_of(0, 0), 0, 1, 1));
}

static void the_widest_range_neither_overflows_nor_drifts(ctest_t *test) {
    ChartScale scale = chart_scale_of(INT32_MIN, INT32_MAX);
    CHECK(test, same(scale, -1500000000, 1500000000, 500000000));
    CHECK_EQ_U64(test, chart_tick_count(&scale, plenty), 7);
    CHECK(test, chart_tick(&scale, 6) == 1500000000);
    CHECK_EQ_U64(test, chart_offset(&scale, 0, extent), extent / 2);
    CHECK_EQ_U64(test, chart_offset(&scale, INT32_MAX, extent), 0);
    CHECK_EQ_U64(test, chart_offset(&scale, INT32_MIN, extent), extent);
}

static void tick_counts_respect_their_limit(ctest_t *test) {
    ChartScale scale = chart_scale_of(0, 330000);
    CHECK_EQ_U64(test, chart_tick_count(&scale, plenty), 5);
    CHECK_EQ_U64(test, chart_tick_count(&scale, 3), 3);
    CHECK(test, chart_tick(&scale, 4) == 400000);
}

CTEST_SUITE("chart_scale",
            {"ticks_land_on_one_two_five_steps", ticks_land_on_one_two_five_steps},
            {"reversed_and_flat_ranges_still_make_a_scale", reversed_and_flat_ranges_still_make_a_scale},
            {"the_widest_range_neither_overflows_nor_drifts", the_widest_range_neither_overflows_nor_drifts},
            {"tick_counts_respect_their_limit", tick_counts_respect_their_limit})
