#include "ctest/ctest.h"
#include "core/frame/motion.h"

enum {
    tick = 1024,
    picture = 16,
    whole_way = 200,
    longest = 40,
    biggest_step = 40
};

static uint32_t share_after(uint32_t since, uint32_t begun, uint32_t pictures) {
    return jui_motion_share(since, begun + pictures * picture * tick, whole_way);
}

static void a_way_goes_up_to_its_end_and_stays(ctest_t *test) {
    uint32_t begun = 5000000;
    uint32_t since = jui_motion_start(0, begun, whole_way, false);
    uint32_t before = 0;
    for (uint32_t i = 0; i < longest; i++) {
        uint32_t share = share_after(since, begun, i);
        CHECK(test, share >= before && share - before <= biggest_step);
        before = share;
    }
    CHECK(test, share_after(since, begun, 0) > 0);
    CHECK_EQ_U64(test, before, jui_motion_full);
}

static void a_way_turned_round_goes_on_from_where_it_is(ctest_t *test) {
    uint32_t begun = 5000000;
    uint32_t since = jui_motion_start(0, begun, whole_way, false);
    for (uint32_t i = 0; i < longest; i++) {
        uint32_t now = begun + i * picture * tick;
        uint32_t stood = jui_motion_share(since, now, whole_way);
        uint32_t left = jui_motion_full - jui_motion_share(jui_motion_start(since, now, whole_way, true), now, whole_way);
        CHECK(test, left <= stood && stood - left <= biggest_step);
    }
}

static void a_way_is_the_same_over_the_wrap_of_the_clock(ctest_t *test) {
    uint32_t begun = 5000000;
    uint32_t since = jui_motion_start(0, begun, whole_way, false);
    for (uint32_t late = 0; late < longest; late++) {
        uint32_t other = UINT32_MAX - late * 7001;
        uint32_t start = jui_motion_start(0, other, whole_way, false);
        for (uint32_t i = 0; i < longest; i++) {
            CHECK_EQ_U64(test, share_after(start, other, i), share_after(since, begun, i));
        }
    }
}

static void without_a_duration_the_end_stands_at_once(ctest_t *test) {
    CHECK_EQ_U64(test, jui_motion_share(jui_motion_start(0, tick, 0, false), tick, 0), jui_motion_full);
}

CTEST_SUITE("motion",
            { "a_way_goes_up_to_its_end_and_stays", a_way_goes_up_to_its_end_and_stays },
            { "a_way_turned_round_goes_on_from_where_it_is", a_way_turned_round_goes_on_from_where_it_is },
            { "a_way_is_the_same_over_the_wrap_of_the_clock", a_way_is_the_same_over_the_wrap_of_the_clock },
            { "without_a_duration_the_end_stands_at_once", without_a_duration_the_end_stands_at_once })
