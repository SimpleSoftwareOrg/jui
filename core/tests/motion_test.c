#include "ctest/ctest.h"

#include "core/frame/motion.h"
#include "core/host/host.h"
#include "theme/theme_axes.h"

enum {
    step_us = 16384,
    ms = 1000,
    longest = 40,
    unit = 1024,
    percent = 100,
    thirds = 3,
    near_share = 3,
    begun = 5000000
};

typedef struct {
    uint32_t theme;
    uint32_t kind;
    uint32_t length;
    uint32_t curve[4];
} Reference;

static const Reference references[] = {
    {JUI_THEME_ID_ANT, jui_way_colour, 200, {645, 45, 355, 1000}},
    {JUI_THEME_ID_ANT, jui_way_opens, 200, {80, 820, 170, 1000}},
    {JUI_THEME_ID_ANT, jui_way_covers, 300, {80, 820, 170, 1000}},
    {JUI_THEME_ID_ANT, jui_way_moves, 300, {645, 45, 355, 1000}},
    {JUI_THEME_ID_MATERIAL, jui_way_colour, 150, {310, 940, 340, 1000}},
    {JUI_THEME_ID_MATERIAL, jui_way_opens, 150, {310, 940, 340, 1000}},
    {JUI_THEME_ID_MATERIAL, jui_way_covers, 200, {340, 800, 340, 1000}},
    {JUI_THEME_ID_MATERIAL, jui_way_moves, 350, {270, 1060, 180, 1000}},
};

enum { reference_count = sizeof references / sizeof references[0] };

static bool full_motion(uint32_t theme) {
    return jui_host_theme(theme, JUI_THEME_MODE_LIGHT, 0) && jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, JUI_THEME_MOTION_FULL, percent);
}

static uint64_t along(uint64_t first, uint64_t second, uint64_t part) {
    uint64_t left = unit - part;
    uint64_t bends = thirds * left * part * (left * first + part * second) / ms;
    return (bends + part * part * part) / unit;
}

static uint64_t expected(const Reference *way, uint32_t step) {
    uint64_t across = (uint64_t)step * step_us * unit * unit / (way->length * (uint64_t)ms);
    uint64_t part = 0;
    while (part < unit && along(way->curve[0], way->curve[2], part) < across) {
        part++;
    }
    uint64_t share = along(way->curve[1], way->curve[3], part) * jui_motion_full / ((uint64_t)unit * unit);
    return share < jui_motion_full ? share : jui_motion_full;
}

static void each_way_follows_its_reference(ctest_t *test) {
    for (uint32_t i = 0; i < reference_count; i++) {
        CHECK(test, full_motion(references[i].theme));
        for (uint32_t step = 0; step < longest; step++) {
            uint64_t share = jui_motion_share(0, step * step_us, references[i].kind);
            uint64_t wanted = expected(&references[i], step);
            CHECK(test, share + near_share >= wanted && share <= wanted + near_share);
        }
    }
}

static void a_way_goes_up_to_its_end_and_stays(ctest_t *test) {
    for (uint32_t i = 0; i < reference_count; i++) {
        CHECK(test, full_motion(references[i].theme));
        uint32_t since = jui_motion_start(begun, 0, references[i].kind);
        uint32_t before = 1;
        for (uint32_t step = 0; step < longest; step++) {
            uint32_t share = jui_motion_share(since, begun + step * step_us, references[i].kind);
            CHECK(test, share >= before);
            before = share;
        }
        CHECK_EQ_U64(test, before, jui_motion_full);
    }
}

static void a_way_begun_at_a_share_stands_there_or_a_step_on(ctest_t *test) {
    for (uint32_t i = 0; i < reference_count; i++) {
        CHECK(test, full_motion(references[i].theme));
        for (uint32_t share = 1; share <= jui_motion_full; share++) {
            uint32_t since = jui_motion_start(begun, share, references[i].kind);
            CHECK(test, jui_motion_share(since, begun, references[i].kind) >= share);
            bool first = begun - since == step_us;
            CHECK(test, first || jui_motion_share(since, begun - step_us, references[i].kind) < share);
        }
    }
}

static void a_way_is_the_same_over_the_wrap_of_the_clock(ctest_t *test) {
    CHECK(test, full_motion(JUI_THEME_ID_ANT));
    for (uint32_t late = 0; late < longest; late++) {
        uint32_t other = UINT32_MAX - late * 7001;
        for (uint32_t step = 0; step < longest; step++) {
            uint32_t share = jui_motion_share(jui_motion_start(other, 0, jui_way_covers), other + step * step_us, jui_way_covers);
            CHECK_EQ_U64(test, share, jui_motion_share(jui_motion_start(begun, 0, jui_way_covers), begun + step * step_us, jui_way_covers));
        }
    }
}

static void with_reduced_motion_the_end_stands_at_once(ctest_t *test) {
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, JUI_THEME_MOTION_REDUCED, percent));
    for (uint32_t kind = 0; kind <= jui_way_count; kind++) {
        CHECK_EQ_U64(test, jui_motion_share(jui_motion_start(begun, 0, kind), begun, kind), jui_motion_full);
    }
}

CTEST_SUITE("motion",
            { "each_way_follows_its_reference", each_way_follows_its_reference },
            { "a_way_goes_up_to_its_end_and_stays", a_way_goes_up_to_its_end_and_stays },
            { "a_way_begun_at_a_share_stands_there_or_a_step_on", a_way_begun_at_a_share_stands_there_or_a_step_on },
            { "a_way_is_the_same_over_the_wrap_of_the_clock", a_way_is_the_same_over_the_wrap_of_the_clock },
            { "with_reduced_motion_the_end_stands_at_once", with_reduced_motion_the_end_stands_at_once })
