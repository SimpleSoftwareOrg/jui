#include "ctest/ctest.h"
#include "core/core.h"

static void even_split(ctest_t *test) {
    CHECK_EQ_U64(test, jui_core_share_of_extent(300, 3, 0), 100);
    CHECK_EQ_U64(test, jui_core_share_of_extent(300, 3, 2), 100);
}

static void remainder_goes_to_first_shares(ctest_t *test) {
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 0), 4);
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 1), 3);
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 2), 3);
}

static void shares_sum_to_extent(ctest_t *test) {
    uint32_t total = 0;
    for (uint32_t share_index = 0; share_index < 7; share_index++) {
        total += jui_core_share_of_extent(1001, 7, share_index);
    }
    CHECK_EQ_U64(test, total, 1001);
}

static void out_of_range_is_zero(ctest_t *test) {
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 0, 0), 0);
    CHECK_EQ_U64(test, jui_core_share_of_extent(10, 3, 3), 0);
    CHECK_EQ_U64(test, jui_core_share_of_extent(UINT32_MAX, 1, 0), UINT32_MAX);
}

CTEST_SUITE("core",
            { "even_split", even_split },
            { "remainder_goes_to_first_shares", remainder_goes_to_first_shares },
            { "shares_sum_to_extent", shares_sum_to_extent },
            { "out_of_range_is_zero", out_of_range_is_zero })
