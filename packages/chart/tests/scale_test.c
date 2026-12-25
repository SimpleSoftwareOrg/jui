#include <stdint.h>

#include "ctest/ctest.h"
#include "packages/chart/src/parts.h"

enum { extent = 1000, plenty = 16 };

static bool same(ChartScale scale, int64_t low, int64_t high, int64_t step) {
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
    ChartScale scale = chart_scale_of(chart_sum(INT64_MIN / 4, INT64_MIN / 4), chart_sum(INT64_MAX / 4, INT64_MAX / 4));
    CHECK(test, same(scale, -1500000000000000000, 1500000000000000000, 500000000000000000));
    CHECK_EQ_U64(test, chart_tick_count(&scale, plenty), 7);
    CHECK(test, chart_tick(&scale, 6) == scale.high);
    CHECK_EQ_U64(test, chart_offset(&scale, 0, extent), extent / 2);
    CHECK_EQ_U64(test, chart_offset(&scale, INT64_MAX, extent), 0);
    CHECK_EQ_U64(test, chart_offset(&scale, INT64_MIN, extent), extent);
}

static void values_past_thirty_two_bits_keep_their_scale(ctest_t *test) {
    CHECK(test, same(chart_scale_of(0, 1073741824), 0, 1500000000, 500000000));
    CHECK(test, same(chart_scale_of(0, 3000000000), 0, 3000000000, 1000000000));
    CHECK(test, same(chart_scale_of(-9007199254740991, 0), -10000000000000000, 0, 2000000000000000));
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
            {"values_past_thirty_two_bits_keep_their_scale", values_past_thirty_two_bits_keep_their_scale},
            {"tick_counts_respect_their_limit", tick_counts_respect_their_limit})
