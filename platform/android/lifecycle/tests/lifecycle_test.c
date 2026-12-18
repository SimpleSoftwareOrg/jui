#include "ctest/ctest.h"
#include "platform/android/lifecycle/lifecycle.h"

enum test_sizes { portrait_width = 1080, portrait_height = 2400, cycle_count = 1000 };

static uint32_t send(struct lifecycle_state *state, uint32_t kind, uint32_t width, uint32_t height) {
    struct lifecycle_event event = {kind, width, height};
    return lifecycle_apply(state, &event);
}

static uint32_t step(struct lifecycle_state *state, uint32_t kind) {
    return send(state, kind, 0, 0);
}

static void launch(struct lifecycle_state *state) {
    lifecycle_reset(state);
    (void)step(state, lifecycle_started);
    (void)step(state, lifecycle_resumed);
    (void)send(state, lifecycle_window_made, portrait_width, portrait_height);
    (void)step(state, lifecycle_focus_gained);
}

static uint32_t leave(struct lifecycle_state *state) {
    uint32_t orders = step(state, lifecycle_paused);
    orders |= step(state, lifecycle_focus_lost);
    orders |= step(state, lifecycle_window_lost);
    return orders | step(state, lifecycle_stopped);
}

static uint32_t come_back(struct lifecycle_state *state) {
    uint32_t orders = step(state, lifecycle_started);
    orders |= step(state, lifecycle_resumed);
    orders |= send(state, lifecycle_window_made, state->width, state->height);
    return orders | step(state, lifecycle_focus_gained);
}

static uint32_t rotate(struct lifecycle_state *state) {
    uint32_t orders = step(state, lifecycle_redraw);
    return orders | send(state, lifecycle_window_resized, state->height, state->width);
}

static void first_window_attaches_and_draws(ctest_t *test) {
    struct lifecycle_state state;
    lifecycle_reset(&state);
    CHECK_EQ_U64(test, step(&state, lifecycle_started), 0);
    CHECK_EQ_U64(test, send(&state, lifecycle_window_made, portrait_width, portrait_height), lifecycle_order_attach | lifecycle_order_draw);
    CHECK(test, state.attached && state.width == portrait_width && state.height == portrait_height);
    CHECK(test, lifecycle_balanced(&state));
}

static void window_before_start_attaches_without_drawing(ctest_t *test) {
    struct lifecycle_state state;
    lifecycle_reset(&state);
    CHECK_EQ_U64(test, send(&state, lifecycle_window_made, portrait_width, portrait_height), lifecycle_order_attach);
    CHECK_EQ_U64(test, step(&state, lifecycle_started), lifecycle_order_draw);
}

static void leaving_releases_and_stops_drawing(ctest_t *test) {
    struct lifecycle_state state;
    launch(&state);
    uint32_t orders = leave(&state);
    CHECK(test, (orders & lifecycle_order_release) != 0);
    CHECK_EQ_U64(test, step(&state, lifecycle_redraw), 0);
    CHECK(test, !state.attached && lifecycle_balanced(&state));
}

static void coming_back_attaches_at_the_old_size(ctest_t *test) {
    struct lifecycle_state state;
    launch(&state);
    (void)leave(&state);
    uint32_t orders = come_back(&state);
    CHECK_EQ_U64(test, orders, lifecycle_order_attach | lifecycle_order_draw);
    CHECK(test, state.attached && state.width == portrait_width);
}

static void rotation_reattaches_at_the_new_size(ctest_t *test) {
    struct lifecycle_state state;
    launch(&state);
    uint32_t orders = rotate(&state);
    CHECK_EQ_U64(test, orders, lifecycle_order_release | lifecycle_order_attach | lifecycle_order_draw);
    CHECK(test, state.width == portrait_height && state.height == portrait_width);
}

static void same_size_resize_only_draws(ctest_t *test) {
    struct lifecycle_state state;
    launch(&state);
    CHECK_EQ_U64(test, send(&state, lifecycle_window_resized, portrait_width, portrait_height), lifecycle_order_draw);
    CHECK_EQ_U64(test, state.attaches, 1);
}

static void thousand_cycles_stay_balanced(ctest_t *test) {
    struct lifecycle_state state;
    launch(&state);
    uint32_t drawn = 0;
    for (uint32_t cycle = 0; cycle < cycle_count; cycle++) {
        uint32_t left = leave(&state);
        drawn += state.attached || (left & lifecycle_order_release) == 0 ? 0u : 1u;
        drawn += (come_back(&state) & lifecycle_order_draw) != 0 ? 1u : 0u;
        drawn += (rotate(&state) & lifecycle_order_draw) != 0 ? 1u : 0u;
    }
    CHECK_EQ_U64(test, drawn, 3u * cycle_count);
    CHECK_EQ_U64(test, state.attaches, 1u + 2u * cycle_count);
    CHECK_EQ_U64(test, state.releases, 2u * cycle_count);
    CHECK_EQ_U64(test, state.refused, 0);
    CHECK(test, lifecycle_balanced(&state) && state.width == portrait_width);
}

static void stray_window_events_are_refused(ctest_t *test) {
    struct lifecycle_state state;
    lifecycle_reset(&state);
    CHECK_EQ_U64(test, step(&state, lifecycle_window_lost), 0);
    CHECK_EQ_U64(test, send(&state, lifecycle_window_resized, 1, 1), 0);
    CHECK_EQ_U64(test, send(&state, lifecycle_window_made, 0, portrait_height), 0);
    CHECK_EQ_U64(test, step(&state, lifecycle_kind_count), 0);
    CHECK_EQ_U64(test, state.refused, 4);
    CHECK(test, !state.attached && lifecycle_balanced(&state));
}

static void second_window_replaces_the_first(ctest_t *test) {
    struct lifecycle_state state;
    launch(&state);
    uint32_t orders = send(&state, lifecycle_window_made, portrait_height, portrait_width);
    CHECK_EQ_U64(test, orders, lifecycle_order_release | lifecycle_order_attach | lifecycle_order_draw);
    CHECK_EQ_U64(test, state.refused, 1);
    CHECK(test, lifecycle_balanced(&state));
}

static void finishing_releases_and_quits_once(ctest_t *test) {
    struct lifecycle_state state;
    launch(&state);
    CHECK_EQ_U64(test, step(&state, lifecycle_finished), lifecycle_order_release | lifecycle_order_quit);
    CHECK_EQ_U64(test, send(&state, lifecycle_window_made, portrait_width, portrait_height), 0);
    CHECK(test, state.finished && !state.attached && lifecycle_balanced(&state));
}

static void mailbox_keeps_order_across_the_wrap(ctest_t *test) {
    static struct lifecycle_mailbox mailbox;
    lifecycle_mailbox_reset(&mailbox);
    struct lifecycle_event event = {lifecycle_redraw, 0, 0};
    struct lifecycle_event taken;
    uint32_t matched = 0;
    for (uint32_t round = 0; round < 3u * lifecycle_mailbox_cap; round++) {
        event.width = round;
        CHECK(test, lifecycle_post(&mailbox, &event));
        matched += lifecycle_take(&mailbox, &taken) && taken.width == round ? 1u : 0u;
    }
    CHECK_EQ_U64(test, matched, 3u * lifecycle_mailbox_cap);
    CHECK(test, !lifecycle_take(&mailbox, &taken));
}

static void full_mailbox_drops_and_counts(ctest_t *test) {
    static struct lifecycle_mailbox mailbox;
    lifecycle_mailbox_reset(&mailbox);
    struct lifecycle_event event = {lifecycle_redraw, 0, 0};
    for (uint32_t index = 0; index < lifecycle_mailbox_cap; index++) {
        CHECK(test, lifecycle_post(&mailbox, &event));
    }
    CHECK(test, !lifecycle_post(&mailbox, &event));
    CHECK_EQ_U64(test, mailbox.dropped, 1);
    CHECK_EQ_U64(test, mailbox.count, lifecycle_mailbox_cap);
}

CTEST_SUITE("lifecycle", {"first_window_attaches_and_draws", first_window_attaches_and_draws},
            {"window_before_start_attaches_without_drawing", window_before_start_attaches_without_drawing},
            {"leaving_releases_and_stops_drawing", leaving_releases_and_stops_drawing},
            {"coming_back_attaches_at_the_old_size", coming_back_attaches_at_the_old_size},
            {"rotation_reattaches_at_the_new_size", rotation_reattaches_at_the_new_size},
            {"same_size_resize_only_draws", same_size_resize_only_draws}, {"thousand_cycles_stay_balanced", thousand_cycles_stay_balanced},
            {"stray_window_events_are_refused", stray_window_events_are_refused},
            {"second_window_replaces_the_first", second_window_replaces_the_first},
            {"finishing_releases_and_quits_once", finishing_releases_and_quits_once},
            {"mailbox_keeps_order_across_the_wrap", mailbox_keeps_order_across_the_wrap},
            {"full_mailbox_drops_and_counts", full_mailbox_drops_and_counts})
