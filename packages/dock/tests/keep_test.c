#include "ctest/ctest.h"

#include <stdio.h>

#include "kit.h"

enum {
    held_shift = dock_known_most,
    letters = 16,
    sets = 20000,
    name_room = 16
};

static const uint32_t basis = 2166136261u;
static const uint32_t prime = 16777619u;
static DockLayout layout;

static uint32_t key_of(const char *name) {
    uint32_t key = basis;
    for (uint32_t i = 0; name[i] != 0; i++) {
        key = (key ^ (uint8_t)name[i]) * prime;
    }
    return key;
}

static uint32_t held(uint32_t tabs, uint32_t chosen) {
    return tabs << held_shift | chosen;
}

static void stand(uint32_t groups, uint32_t named) {
    dock_one_group(&layout, layout.known);
    layout.panel_count = named & dock_byte_mask;
    layout.node_count = groups & dock_byte_mask;
    for (uint32_t i = 0; i < named; i++) {
        layout.panels[i].group = i % groups & dock_byte_mask;
        layout.nodes[i % groups].open = i % groups & dock_byte_mask;
    }
}

static void know(const char *const *names, uint32_t count) {
    layout.known = count & dock_byte_mask;
    for (uint32_t i = 0; i < count; i++) {
        layout.keys[i] = key_of(names[i]);
    }
    stand(1, count);
}

static uint32_t opened_by(const DockKept *kept) {
    return dock_recall(&layout, kept) & dock_half_mask;
}

static void a_choice_follows_its_value(ctest_t *test) {
    static const char *const before[] = {"runs", "alarms", "cost"};
    static const char *const turned[] = {"cost", "alarms", "runs"};
    static const char *const front[] = {"queue", "runs", "alarms"};
    know(before, 3);
    DockKept kept = dock_keep(&layout, held(7, 2));
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(7, 2));
    know(turned, 3);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(7, 2));
    know(front, 3);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(6, 4));
}

static void a_value_that_is_gone_is_forgotten(ctest_t *test) {
    static const char *const before[] = {"runs", "alarms", "cost"};
    static const char *const after[] = {"runs", "cost", "queue"};
    know(before, 3);
    DockKept kept = dock_keep(&layout, held(7, 2));
    know(after, 3);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(3, 0));
    kept = dock_keep(&layout, held(3, 0));
    know(before, 3);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(5, 0));
}

static void an_open_tab_behind_one_that_is_not_held_stays_open(ctest_t *test) {
    static const char *const names[] = {"runs", "alarms", "cost"};
    static const char *const turned[] = {"cost", "alarms", "runs"};
    know(names, 3);
    DockKept kept = dock_keep(&layout, held(6, 4));
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(6, 4));
    know(turned, 3);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(3, 1));
}

static void nothing_held_keeps_nothing(ctest_t *test) {
    static const char *const names[] = {"runs", "alarms", "cost"};
    know(names, 3);
    DockKept kept = dock_keep(&layout, 0);
    CHECK_EQ_U64(test, kept.words[0] | kept.words[1] | kept.words[2] | kept.words[3], 0);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), 0);
}

static void newcomer(ctest_t *test, const char *name) {
    static const char *const before[] = {"runs", "alarms", "cost"};
    const char *const front[] = {name, "runs", "alarms", "cost"};
    const char *const instead[] = {name, "runs", "cost"};
    know(before, 3);
    DockKept kept = dock_keep(&layout, held(7, 2));
    know(front, 4);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(14, 4));
    know(instead, 3);
    CHECK_EQ_U64(test, dock_recall(&layout, &kept), held(6, 0));
}

static void multiple_is_not_taken_for_alarms(ctest_t *test) {
    newcomer(test, "multiple");
}

static void isolated_is_not_taken_for_alarms(ctest_t *test) {
    newcomer(test, "isolated");
}

static void turn_round(void) {
    for (uint32_t i = 0; i < letters / 2; i++) {
        uint32_t key = layout.keys[i];
        layout.keys[i] = layout.keys[letters - 1 - i];
        layout.keys[letters - 1 - i] = key;
    }
}

static void sixteen_values_that_differ_in_the_last_letter(ctest_t *test) {
    char name[] = "panel_a";
    layout.known = letters;
    for (uint32_t i = 0; i < letters; i++) {
        name[sizeof name - 2] = (char)('a' + i);
        layout.keys[i] = key_of(name);
    }
    for (uint32_t first = 0; first <= letters - dock_groups_most; first++) {
        uint32_t chosen = 255u << first;
        stand(dock_groups_most, letters);
        DockKept kept = dock_keep(&layout, held(dock_half_mask, chosen));
        CHECK_EQ_U64(test, opened_by(&kept), chosen);
        turn_round();
        CHECK_EQ_U64(test, opened_by(&kept), 255u << (letters - dock_groups_most - first));
        turn_round();
    }
}

static uint32_t name_key(uint32_t set, uint32_t index) {
    char name[name_room];
    (void)snprintf(name, sizeof name, "p%u_%u", set, index);
    return key_of(name);
}

static void learn(uint32_t set, uint32_t names, uint32_t newcomers) {
    layout.known = (names + newcomers) & dock_byte_mask;
    for (uint32_t i = 0; i < names + newcomers; i++) {
        layout.keys[i] = i < newcomers ? name_key(set, letters + i) : name_key(set, i - newcomers);
    }
}

static uint32_t wrong_openings(uint32_t groups, uint32_t newcomers) {
    uint32_t wrong = 0;
    uint32_t names = letters - newcomers;
    uint32_t chosen = (1u << groups) - 1;
    for (uint32_t set = 0; set < sets; set++) {
        learn(set, names, 0);
        stand(groups, names);
        DockKept kept = dock_keep(&layout, held((1u << names) - 1, chosen));
        learn(set, names, newcomers);
        stand(groups, letters);
        wrong += dock_recall(&layout, &kept) == held((1u << names) - 1, chosen) << newcomers ? 0 : 1;
    }
    return wrong;
}

static void newcomers_never_move_the_open_tabs(ctest_t *test) {
    for (uint32_t groups = 1; groups <= dock_groups_most; groups++) {
        CHECK_EQ_U64(test, wrong_openings(groups, letters - dock_panels_most), 0);
    }
}

static bool star_shows(uint32_t set, uint32_t groups) {
    uint32_t names = groups + set % (dock_panels_most - groups);
    learn(set, names, 0);
    stand(groups, names);
    DockKept kept = dock_keep(&layout, held((1u << names) - 1, (1u << groups) - 1));
    learn(set, names, 1);
    stand(groups, names + 1);
    layout.nodes[0].open = 0;
    dock_choose(&layout, dock_settle(&layout, dock_recall(&layout, &kept)));
    return layout.nodes[0].open == 0;
}

static void a_new_star_always_comes_to_the_front(ctest_t *test) {
    for (uint32_t groups = 1; groups <= dock_groups_most; groups++) {
        uint32_t behind = 0;
        for (uint32_t set = 0; set < sets; set++) {
            behind += star_shows(set, groups) ? 0 : 1;
        }
        CHECK_EQ_U64(test, behind, 0);
    }
}

static void what_was_held_stays_behind_the_open_tab(ctest_t *test) {
    static const char *const before[] = {"runs", "alarms", "cost"};
    static const char *const moved[] = {"cost", "runs", "alarms"};
    know(before, 3);
    DockKept kept = dock_keep(&layout, held(7, 2));
    know(moved, 3);
    layout.nodes[0].open = 0;
    uint32_t state = dock_settle(&layout, dock_recall(&layout, &kept));
    dock_choose(&layout, state);
    CHECK_EQ_U64(test, state, held(7, 4));
    CHECK_EQ_U64(test, layout.nodes[0].open, 2);
    CHECK_EQ_U64(test, layout.opened, dock_nothing);
}

CTEST_SUITE("keep",
            { "a_choice_follows_its_value", a_choice_follows_its_value },
            { "a_value_that_is_gone_is_forgotten", a_value_that_is_gone_is_forgotten },
            { "an_open_tab_behind_one_that_is_not_held_stays_open", an_open_tab_behind_one_that_is_not_held_stays_open },
            { "nothing_held_keeps_nothing", nothing_held_keeps_nothing },
            { "multiple_is_not_taken_for_alarms", multiple_is_not_taken_for_alarms },
            { "isolated_is_not_taken_for_alarms", isolated_is_not_taken_for_alarms },
            { "sixteen_values_that_differ_in_the_last_letter", sixteen_values_that_differ_in_the_last_letter },
            { "newcomers_never_move_the_open_tabs", newcomers_never_move_the_open_tabs },
            { "a_new_star_always_comes_to_the_front", a_new_star_always_comes_to_the_front },
            { "what_was_held_stays_behind_the_open_tab", what_was_held_stays_behind_the_open_tab })
