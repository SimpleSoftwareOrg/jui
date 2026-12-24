#include "ctest/ctest.h"

#include "kit.h"

enum {
    held_most = 12,
    seeds = 4000,
    three_tabs = 3,
    held_shift = dock_known_most
};

static DockLayout layout;

static uint32_t held(uint32_t tabs, uint32_t chosen) {
    return tabs << held_shift | chosen;
}

static void know(uint32_t first, uint32_t second, uint32_t third) {
    layout.known = three_tabs;
    layout.keys[0] = first;
    layout.keys[1] = second;
    layout.keys[2] = third;
}

static void a_choice_follows_its_value(ctest_t *test) {
    know(10, 20, 30);
    DockKept kept = dock_keep(&layout, held(7, 2));
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(7, 2));
    know(30, 20, 10);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(7, 2));
    know(20, 30, 10);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(7, 1));
    know(40, 10, 20);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(6, 4));
}

static void a_value_that_is_gone_is_forgotten(ctest_t *test) {
    know(10, 20, 30);
    DockKept kept = dock_keep(&layout, held(7, 2));
    know(10, 30, 40);
    uint32_t state = dock_recall(&layout, &kept);
    CHECK_EQ_U64(test, state, held(3, 0));
    kept = dock_keep(&layout, state);
    know(10, 20, 30);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(5, 0));
}

static void nothing_chosen_keeps_nothing(ctest_t *test) {
    know(10, 20, 30);
    DockKept kept = dock_keep(&layout, 0);
    CHECK_EQ_U64(test, kept.words[0] | kept.words[1] | kept.words[2] | kept.words[3], 0);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), 0);
}

static void turn_round(void) {
    for (uint32_t i = 0; i < dock_known_most / 2; i++) {
        uint32_t key = layout.keys[i];
        layout.keys[i] = layout.keys[dock_known_most - 1 - i];
        layout.keys[dock_known_most - 1 - i] = key;
    }
}

static uint32_t turned(uint32_t bits) {
    uint32_t all = 0;
    for (uint32_t i = 0; i < dock_known_most; i++) {
        all |= (bits >> i & 1) << (dock_known_most - 1 - i);
    }
    return all;
}

static void no_two_of_sixteen_tabs_are_taken_for_each_other(ctest_t *test) {
    uint32_t wrong = 0;
    for (uint32_t seed = 0; seed < seeds; seed++) {
        uint32_t tabs = ((1u << held_most) - 1) << seed % 5;
        uint32_t chosen = tabs & seed * 40503u;
        kit_keys(&layout, dock_known_most, seed * 77u);
        DockKept kept = dock_keep(&layout, held(tabs, chosen));
        wrong += dock_recall(&layout, &kept) == held(tabs, chosen) ? 0 : 1;
        turn_round();
        wrong += dock_recall(&layout, &kept) == held(turned(tabs), turned(chosen)) ? 0 : 1;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void the_chosen_ones_are_kept_before_the_others(ctest_t *test) {
    kit_keys(&layout, dock_known_most, 1);
    DockKept kept = dock_keep(&layout, held(dock_half_mask, 1u << 15));
    uint32_t state = dock_recall(&layout, &kept);
    CHECK_EQ_U64(test, state & dock_half_mask, 1u << 15);
    CHECK_EQ_U64(test, state >> held_shift, 1u << 15 | 2047);
}

CTEST_SUITE("keep",
            { "a_choice_follows_its_value", a_choice_follows_its_value },
            { "a_value_that_is_gone_is_forgotten", a_value_that_is_gone_is_forgotten },
            { "nothing_chosen_keeps_nothing", nothing_chosen_keeps_nothing },
            { "no_two_of_sixteen_tabs_are_taken_for_each_other", no_two_of_sixteen_tabs_are_taken_for_each_other },
            { "the_chosen_ones_are_kept_before_the_others", the_chosen_ones_are_kept_before_the_others })
