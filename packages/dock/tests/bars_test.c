#include "ctest/ctest.h"

#include <stdio.h>
#include <string.h>

#include "kit.h"

enum {
    tab_height = 32,
    window_width = 1280,
    window_height = 800,
    past_the_end = 5000,
    first_bar = 16,
    least_width = 3 * dock_least_width + 2 * dock_gap,
    widest = 2000,
    asked = 437
};

static const char four[] = "row(300:tabs(a),400:column(500:tabs(b,c),500:tabs(d)),300:tabs(e))";
static DockLayout layout;

static void place(const char *text, uint32_t left_out, uint32_t held, uint32_t share) {
    (void)kit_read(&layout, text, (uint32_t)strlen(text));
    kit_know_all(&layout, left_out);
    layout.bar = tab_height;
    layout.held = held;
    layout.held_share = share;
    dock_arrange(&layout, dock_nothing, 0, sdk_size(window_width, window_height));
}

static uint32_t number_at(uint32_t place_of_bar) {
    uint32_t bar = dock_bar_of(&layout, place_of_bar);
    return bar != 0 ? dock_bar_number(&layout, bar) : 0;
}

static void bars_count_in_reading_order(ctest_t *test) {
    place(four, 0, dock_nothing, 0);
    CHECK_EQ_U64(test, number_at(first_bar + 1), 1);
    CHECK_EQ_U64(test, number_at(first_bar + 3), 2);
    CHECK_EQ_U64(test, number_at(first_bar + 4), 3);
    CHECK_EQ_U64(test, number_at(first_bar), 0);
    CHECK_EQ_U64(test, number_at(first_bar + 2), 0);
}

static void a_part_that_is_not_shown_keeps_its_bars_number(ctest_t *test) {
    place("row(200:tabs(a),200:tabs(b),300:tabs(c),300:tabs(d))", 1 << 1, dock_nothing, 0);
    CHECK_EQ_U64(test, number_at(first_bar + 1), 0);
    CHECK_EQ_U64(test, number_at(first_bar + 2), 0);
    CHECK_EQ_U64(test, number_at(first_bar + 3), 3);
}

static void the_bar_is_the_gap_between_two_parts(ctest_t *test) {
    place(four, 0, dock_nothing, 0);
    uint32_t bar = dock_bar_of(&layout, first_bar + 3);
    DockSpot spot = dock_bar_spot(&layout, bar, 0);
    CHECK_EQ_U64(test, bar, 4);
    CHECK_EQ_U64(test, spot.point, layout.nodes[4].point - sdk_point(0, dock_gap));
    CHECK_EQ_U64(test, spot.size, sdk_size(sdk_width(layout.nodes[2].size), dock_gap));
    CHECK_EQ_U64(test, sdk_top(spot.point), sdk_top(layout.nodes[3].point) + sdk_height(layout.nodes[3].size));
    CHECK_EQ_U64(test, dock_bar_share(&layout, bar), dock_whole / 2);
}

static void a_finger_reaches_the_bar_from_beside_it(ctest_t *test) {
    place(four, 0, dock_nothing, 0);
    uint32_t bar = dock_bar_of(&layout, first_bar + 1);
    CHECK_EQ_U64(test, bar, 2);
    SdkPoint inside = dock_bar_spot(&layout, bar, 0).point + sdk_point(0, window_height / 4);
    CHECK_EQ_U64(test, dock_bar_at(&layout, inside, 0), first_bar + 1);
    CHECK_EQ_U64(test, dock_bar_at(&layout, inside - sdk_point(1, 0), 0), dock_nothing);
    CHECK_EQ_U64(test, dock_bar_at(&layout, inside - sdk_point(dock_bar_reach, 0), dock_bar_reach), first_bar + 1);
    CHECK_EQ_U64(test, dock_bar_at(&layout, inside - sdk_point(dock_bar_reach + 1, 0), dock_bar_reach), dock_nothing);
    CHECK_EQ_U64(test, dock_bar_at(&layout, inside + sdk_point(dock_gap + dock_bar_reach, 0), dock_bar_reach), dock_nothing);
}

static void a_held_bar_moves_its_two_neighbours_only(ctest_t *test) {
    place(four, 0, dock_nothing, 0);
    SdkSize last = layout.nodes[5].size;
    SdkPoint start = layout.nodes[5].point;
    CHECK(test, !layout.moved);
    place(four, 0, first_bar + 1, asked);
    CHECK(test, layout.moved);
    CHECK_EQ_U64(test, layout.nodes[1].share, 305);
    CHECK_EQ_U64(test, layout.nodes[2].share, 395);
    CHECK_EQ_U64(test, layout.nodes[5].size, last);
    CHECK_EQ_U64(test, layout.nodes[5].point, start);
    place(four, 0, first_bar + 1, 429);
    CHECK(test, !layout.moved);
}

static uint32_t share_with(uint32_t start) {
    place(four, 0, dock_nothing, 0);
    return dock_share_at(&layout, dock_bar_of(&layout, first_bar + 1), start);
}

static void the_bar_stands_where_it_was_pulled_to(ctest_t *test) {
    uint32_t farthest = 0;
    for (uint32_t start = 225; start < 630; start++) {
        place(four, 0, first_bar + 1, share_with(start));
        uint32_t stands = sdk_left(layout.nodes[2].point) - dock_gap;
        farthest = dock_more(farthest, stands > start ? stands - start : start - stands);
    }
    CHECK(test, farthest <= 2);
}

static void a_bar_pulled_past_its_ends_keeps_the_least_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, share_with(0), dock_share_least);
    CHECK_EQ_U64(test, share_with(past_the_end), dock_share_most);
    place(four, 0, first_bar + 1, share_with(0));
    CHECK(test, kit_least(&layout));
    place(four, 0, first_bar + 1, share_with(past_the_end));
    CHECK(test, kit_least(&layout) && kit_apart(&layout) && kit_inside(&layout));
}

static void deal(uint32_t first, uint32_t second, uint32_t width, uint32_t share) {
    static char text[64];
    uint32_t rest = dock_whole - first - second;
    int length = rest > 0 ? snprintf(text, sizeof text, "row(%u:tabs(a),%u:tabs(b),%u:tabs(c))", first, second, rest)
                          : snprintf(text, sizeof text, "row(%u:tabs(a),%u:tabs(b))", first, second);
    (void)kit_read(&layout, text, (uint32_t)length);
    kit_know_all(&layout, 0);
    layout.bar = tab_height;
    layout.held = share > 0 ? first_bar + 1 : dock_nothing;
    layout.held_share = share;
    dock_arrange(&layout, dock_nothing, 0, sdk_size(width, window_height));
}

static bool rests_where_it_stood(uint32_t first, uint32_t second, uint32_t width) {
    deal(first, second, width, 0);
    SdkPoint start = dock_bar_spot(&layout, 2, 0).point;
    uint32_t share = dock_share_at(&layout, 2, sdk_left(start));
    deal(first, second, width, share);
    return !layout.moved && layout.nodes[1].share == first && dock_bar_spot(&layout, 2, 0).point == start;
}

static bool steps_there_and_back(uint32_t first, uint32_t second, uint32_t width, bool back) {
    deal(first, second, width, 0);
    uint32_t share = dock_share_beside(&layout, 2, back);
    if (share == dock_share_least || share == dock_share_most) {
        return true;
    }
    deal(first, second, width, share);
    uint32_t moved = layout.nodes[1].share;
    deal(moved, first + second - moved, width, 0);
    share = dock_share_beside(&layout, 2, !back);
    if (share == dock_share_least || share == dock_share_most) {
        return moved != first;
    }
    deal(moved, first + second - moved, width, share);
    return moved != first && layout.nodes[1].share == first;
}

static void every_pair_of_shares_at_every_width_keeps_its_place(ctest_t *test) {
    uint32_t wrong = 0;
    uint32_t width = least_width;
    for (uint32_t first = 1; first < dock_whole; first++) {
        for (uint32_t second = 1; second <= dock_whole - first; second++) {
            wrong += rests_where_it_stood(first, second, width) ? 0 : 1;
            wrong += steps_there_and_back(first, second, width, width % 2 == 0) ? 0 : 1;
            width = width < widest ? width + 1 : least_width;
        }
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static uint32_t next(uint32_t place_now, bool back) {
    uint32_t bar = dock_bar_beside(&layout, place_now, back);
    return bar != 0 ? dock_bar_place(&layout, bar) : dock_nothing;
}

static void the_keys_go_through_the_bars_and_back(ctest_t *test) {
    place(four, 0, dock_nothing, 0);
    CHECK_EQ_U64(test, next(2, false), first_bar + 1);
    CHECK_EQ_U64(test, next(first_bar + 1, false), first_bar + 3);
    CHECK_EQ_U64(test, next(first_bar + 4, false), dock_nothing);
    CHECK_EQ_U64(test, next(2, true), first_bar + 4);
    CHECK_EQ_U64(test, next(first_bar + 1, true), dock_nothing);
}

static void a_marked_bar_stays_marked_until_it_goes(ctest_t *test) {
    place(four, 0, dock_nothing, 0);
    CHECK_EQ_U64(test, dock_marked(&layout, first_bar + 3, 0), first_bar + 3);
    place("tabs(a,b,c,d,e)", 0, dock_nothing, 0);
    CHECK_EQ_U64(test, dock_marked(&layout, first_bar + 3, 0), 0);
    CHECK_EQ_U64(test, next(0, false), dock_nothing);
}

CTEST_SUITE("bars",
            { "bars_count_in_reading_order", bars_count_in_reading_order },
            { "a_part_that_is_not_shown_keeps_its_bars_number", a_part_that_is_not_shown_keeps_its_bars_number },
            { "the_bar_is_the_gap_between_two_parts", the_bar_is_the_gap_between_two_parts },
            { "a_finger_reaches_the_bar_from_beside_it", a_finger_reaches_the_bar_from_beside_it },
            { "a_held_bar_moves_its_two_neighbours_only", a_held_bar_moves_its_two_neighbours_only },
            { "the_bar_stands_where_it_was_pulled_to", the_bar_stands_where_it_was_pulled_to },
            { "a_bar_pulled_past_its_ends_keeps_the_least_sizes", a_bar_pulled_past_its_ends_keeps_the_least_sizes },
            { "every_pair_of_shares_at_every_width_keeps_its_place", every_pair_of_shares_at_every_width_keeps_its_place },
            { "the_keys_go_through_the_bars_and_back", the_keys_go_through_the_bars_and_back },
            { "a_marked_bar_stays_marked_until_it_goes", a_marked_bar_stays_marked_until_it_goes })
