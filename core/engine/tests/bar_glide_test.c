#include <stdio.h>

#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root, slot_item, slot_label,
    item_total = 200, window_width = 400, bar_x = 370,
    start_time = 1000000, step_time = 16000, pull_wait = 8000, rest_wait = 110000,
    tremble_count = 6, key_end = records_key_named_base + 10
};

static const int32_t tremble_x[tremble_count] = {1, -2, 3, -3, 2, -1};
static const int32_t tremble_y[tremble_count] = {-1, 2, -3, 2, -2, 3};
static const uint32_t edge_distances[5] = {5, 15, 25, 35, 42};
static JuiEngine engine;
static char path[32];
static uint64_t clock_now;

static void items_screen(uint32_t profile) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, window_width, 200);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Button");
    kit_child_at(&engine, slot_item, "child", slot_label);
    kit_action(&engine, slot_item, "pick", "/picked");
    kit_component(&engine, slot_label, "label", "Text");
    kit_bound(&engine, slot_label, "text", "name");
    for (uint32_t i = 0; i < item_total; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
    clock_now = start_time;
    kit_preferences(&engine, records_motion_full, profile);
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static const JuiScroll *only_scroll(void) {
    jui_engine_frame(&engine);
    return engine.frame.scroll_count == 1 ? &engine.frame.scrolls[0] : 0;
}

static JuiThumb thumb_now(void) {
    JuiThumb thumb = {0, 0, 0, 0, 0};
    const JuiScroll *scroll = only_scroll();
    bool shown = scroll != 0 && jui_scroll_thumb(&engine, scroll, &thumb);
    (void)shown;
    return thumb;
}

static uint32_t offset_now(void) {
    const JuiScroll *scroll = only_scroll();
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static uint32_t distance(uint32_t first, uint32_t second) {
    return first > second ? first - second : second - first;
}

static void touch(uint32_t phase, uint32_t left, uint32_t top, uint64_t wait) {
    clock_now += wait;
    kit_touch_at(&engine, phase, (KitPlace){left, top, clock_now});
}

static void tick(uint64_t elapsed) {
    clock_now += elapsed;
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static void tremble(uint32_t left, uint32_t top, uint32_t index) {
    uint32_t slot = index % tremble_count;
    touch(records_pointer_move, (uint32_t)((int32_t)left + tremble_x[slot]), (uint32_t)((int32_t)top + tremble_y[slot]), step_time);
}

static void flick_at(uint32_t start_y, int32_t step) {
    touch(records_pointer_down, 100, start_y, step_time);
    touch(records_pointer_move, 100, (uint32_t)((int32_t)start_y + step), step_time);
    touch(records_pointer_move, 100, (uint32_t)((int32_t)start_y + step * 2), step_time);
    touch(records_pointer_up, 100, (uint32_t)((int32_t)start_y + step * 2), step_time);
    tick(step_time);
    tick(step_time);
    jui_engine_outbox_clear(&engine);
}

static void flick_glide_on(uint32_t profile, bool forward) {
    items_screen(profile);
    if (!forward) {
        kit_key(&engine, key_end, 0);
    }
    kit_scroll(&engine, 100, 100, forward ? 400 : -400);
    flick_at(forward ? 150 : 50, forward ? -30 : 30);
}

static void flick_glide(bool forward) {
    flick_glide_on(records_scroll_ios, forward);
}

static void spring_at_top(void) {
    items_screen(records_scroll_ios);
    touch(records_pointer_down, 100, 50, step_time);
    touch(records_pointer_move, 100, 130, step_time);
    touch(records_pointer_up, 100, 130, step_time);
    tick(step_time);
    jui_engine_outbox_clear(&engine);
}

static void spring_at_bottom(void) {
    items_screen(records_scroll_ios);
    kit_key(&engine, key_end, 0);
    kit_scroll(&engine, 100, 100, -100);
    touch(records_pointer_down, 100, 150, step_time);
    touch(records_pointer_move, 100, 70, step_time);
    touch(records_pointer_up, 100, 70, step_time);
    for (uint32_t i = 0; i < 40 && !engine.drag.springing; i++) {
        tick(step_time);
    }
    jui_engine_outbox_clear(&engine);
}

static void hold_with_tremble(ctest_t *test, uint32_t left, uint32_t top, uint32_t kept) {
    for (uint32_t i = 0; i < tremble_count; i++) {
        tremble(left, top, i);
        CHECK(test, engine.drag.bar_hold && !engine.drag.thumb && !engine.drag.dragging && !engine.drag.gliding && offset_now() == kept);
    }
    tremble(left, top, 0);
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold && !engine.press.active);
}

static void caught_during_glide_with_tremble(ctest_t *test) {
    flick_glide(true);
    CHECK(test, engine.drag.gliding);
    uint32_t caught = offset_now();
    JuiThumb shown = thumb_now();
    uint32_t top = shown.start + 5;
    touch(records_pointer_down, bar_x, top, step_time);
    CHECK(test, engine.drag.bar_hold && !engine.drag.gliding && !engine.drag.dragging && !engine.press.armed);
    hold_with_tremble(test, bar_x, top, caught);
    touch(records_pointer_move, bar_x, top + 60, step_time);
    CHECK(test, distance(thumb_now().start, shown.start + 60) <= 1 && offset_now() > caught + 60);
    touch(records_pointer_up, bar_x, top + 60, step_time);
    CHECK(test, !engine.drag.thumb && jui_engine_outbox(&engine).length == 0);
}

static void check_spring_caught(ctest_t *test, uint32_t start, uint32_t limit) {
    CHECK(test, engine.drag.thumb);
    CHECK(test, !engine.drag.springing);
    CHECK_EQ_U64(test, (uint64_t)(int64_t)engine.drag.over, 0);
    CHECK(test, offset_now() <= limit);
    CHECK(test, distance(thumb_now().start, start) <= 1);
}

static void hold_spring_with_tremble(ctest_t *test, uint32_t top, int32_t over, uint32_t limit) {
    uint32_t start = thumb_now().start;
    touch(records_pointer_down, bar_x, top, step_time);
    CHECK(test, engine.drag.bar_hold);
    CHECK(test, !engine.drag.springing);
    CHECK(test, !engine.drag.dragging);
    CHECK(test, !engine.press.armed);
    for (uint32_t i = 0; i < tremble_count; i++) {
        tremble(bar_x, top, i);
        CHECK(test, engine.drag.bar_hold && !engine.drag.thumb);
        CHECK_EQ_U64(test, (uint64_t)(int64_t)engine.drag.over, (uint64_t)(int64_t)over);
    }
    tremble(bar_x, top, 0);
    check_spring_caught(test, start, limit);
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void release_spring_early(ctest_t *test, uint32_t top, uint32_t limit) {
    touch(records_pointer_down, bar_x, top, step_time);
    CHECK(test, engine.drag.bar_hold);
    CHECK(test, !engine.drag.springing);
    for (uint32_t i = 0; i < 5; i++) {
        tremble(bar_x, top, i);
    }
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK(test, !engine.drag.thumb);
    CHECK(test, engine.drag.springing);
    for (uint32_t i = 0; i < 200; i++) {
        tick(step_time);
    }
    CHECK(test, !engine.drag.springing);
    CHECK_EQ_U64(test, (uint64_t)(int64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, offset_now(), limit);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void caught_during_spring_with_tremble(ctest_t *test) {
    spring_at_top();
    CHECK(test, engine.drag.springing && engine.drag.over < 0);
    hold_spring_with_tremble(test, thumb_now().start + 5, engine.drag.over, 0);
    spring_at_top();
    release_spring_early(test, thumb_now().start + 5, 0);
    spring_at_bottom();
    uint32_t limit = jui_scroll_limit(only_scroll());
    CHECK(test, engine.drag.springing && engine.drag.over > 0);
    hold_spring_with_tremble(test, thumb_now().start + 5, engine.drag.over, limit);
    spring_at_bottom();
    release_spring_early(test, thumb_now().start + 5, limit);
}

static void released_before_hold_during_glide(ctest_t *test) {
    flick_glide(true);
    uint32_t caught = offset_now();
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, step_time);
    for (uint32_t i = 0; i < 5; i++) {
        tremble(bar_x, top, i);
    }
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK(test, !engine.drag.thumb && !engine.drag.bar_hold && !engine.drag.gliding && !engine.press.active);
    tick(500000);
    CHECK(test, offset_now() == caught && jui_engine_outbox(&engine).length == 0);
}

static void check_bar_flick_scroll(ctest_t *test, bool forward, uint32_t top, uint32_t caught) {
    int32_t way = forward ? -1 : 1;
    touch(records_pointer_move, bar_x, (uint32_t)((int32_t)top + way * 11), step_time);
    CHECK(test, !engine.drag.bar_hold);
    CHECK(test, engine.drag.dragging);
    CHECK(test, !engine.drag.thumb);
    CHECK_EQ_U64(test, offset_now(), (uint64_t)((int32_t)caught - way));
    touch(records_pointer_move, bar_x, (uint32_t)((int32_t)top + way * 21), step_time);
    CHECK_EQ_U64(test, offset_now(), (uint64_t)((int32_t)caught - way * 11));
    touch(records_pointer_up, bar_x, (uint32_t)((int32_t)top + way * 33), step_time);
    uint32_t released = offset_now();
    CHECK(test, !engine.drag.thumb && engine.drag.gliding);
    tick(100000);
    CHECK(test, forward ? offset_now() > released : offset_now() < released);
}

static void check_bar_flick(ctest_t *test, bool forward) {
    flick_glide(forward);
    CHECK(test, engine.drag.gliding);
    uint32_t caught = offset_now();
    uint32_t top = thumb_now().start + 10;
    touch(records_pointer_down, bar_x, top, step_time);
    for (uint32_t i = 0; i < 3; i++) {
        tremble(bar_x, top, i);
        CHECK(test, engine.drag.bar_hold && !engine.drag.dragging);
        CHECK_EQ_U64(test, offset_now(), caught);
    }
    check_bar_flick_scroll(test, forward, top, caught);
}

static void flick_on_bar_during_glide_scrolls_at_once(ctest_t *test) {
    check_bar_flick(test, true);
    check_bar_flick(test, false);
}

static void check_three_quick_flicks(ctest_t *test, uint32_t profile) {
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t left = window_width - edge_distances[i];
        items_screen(profile);
        kit_scroll(&engine, 100, 100, 2000);
        flick_at(150, -30);
        uint32_t start = offset_now();
        for (uint32_t j = 0; j < 3; j++) {
            JuiThumb shown = thumb_now();
            uint32_t top = shown.start + shown.length / 2;
            uint32_t end = top > 40 ? top - 40 : 1;
            touch(records_pointer_down, left, top, step_time);
            touch(records_pointer_move, left, (top + end) / 2, pull_wait);
            touch(records_pointer_move, left, end, pull_wait);
            touch(records_pointer_up, left, end, pull_wait);
            CHECK(test, !engine.drag.thumb);
        }
        tick(100000);
        CHECK(test, offset_now() > start + 200);
    }
}

static void three_quick_flicks_scroll(ctest_t *test) {
    check_three_quick_flicks(test, records_scroll_ios);
    check_three_quick_flicks(test, records_scroll_android);
}

static void show_bar_at_rest(uint32_t profile) {
    items_screen(profile);
    touch(records_pointer_down, 100, 150, step_time);
    tick(step_time);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){100, 135, clock_now});
    tick(step_time);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){100, 120, clock_now});
    tick(100000);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){100, 120, clock_now});
    touch(records_pointer_up, 100, 120, step_time);
    tick(0);
    jui_engine_outbox_clear(&engine);
}

static void check_catch_at_idle(ctest_t *test, uint32_t profile, uint64_t idle) {
    show_bar_at_rest(profile);
    tick(engine.drag.moved_at + idle - engine.clock);
    uint32_t before = jui_scroll_bar_shown(&engine, only_scroll(), engine.clock);
    CHECK(test, before > 0 && (idle < 1700000 || before < jui_scroll_bar_opaque));
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, 0);
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    tick(160000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
}

static void bar_catchable_while_seen_and_last_100ms(ctest_t *test) {
    static const uint64_t idles[] = {50000, 500000, 1490000, 1550000, 1650000, 1705000, 1750000, 1795000};
    for (uint32_t i = 0; i < sizeof idles / sizeof idles[0]; i++) {
        check_catch_at_idle(test, records_scroll_ios, idles[i]);
        check_catch_at_idle(test, records_scroll_android, idles[i]);
    }
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1800000 - engine.clock);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
    touch(records_pointer_down, bar_x, thumb_now().start + 5, 0);
    CHECK(test, !engine.drag.bar_hold && !engine.drag.thumb);
}

static void holding_thumb_past_fade_stays_opaque_on_release(ctest_t *test) {
    show_bar_at_rest(records_scroll_android);
    tick(50000);
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, 0);
    tick(160000);
    CHECK(test, engine.drag.thumb);
    tick(2000000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
}

static void drag_off_fading_bar_keeps_full_opacity(ctest_t *test) {
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1750000 - engine.clock);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 42);
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, 0);
    CHECK(test, engine.drag.thumb && jui_scroll_bar_shown(&engine, only_scroll(), engine.clock) == jui_scroll_bar_opaque);
    tick(100000);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){bar_x, top + 9, clock_now});
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold && !engine.drag.dragging);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
}

static void early_release_keeps_fading_bar_opaque(ctest_t *test, uint64_t hold, uint32_t phase) {
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1750000 - engine.clock);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 42);
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, 0);
    CHECK(test, engine.drag.thumb && jui_scroll_bar_shown(&engine, only_scroll(), engine.clock) == jui_scroll_bar_opaque);
    tick(hold);
    touch(phase, bar_x, top, 0);
    CHECK(test, !engine.drag.bar_hold && !engine.drag.thumb && jui_engine_animating(&engine));
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    tick(1300000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    tick(250000);
    uint32_t fading = jui_scroll_bar_shown(&engine, only_scroll(), engine.clock);
    CHECK(test, fading > 0 && fading < jui_scroll_bar_opaque);
    tick(300000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
}

static void early_release_on_fading_bar_fades_out(ctest_t *test) {
    early_release_keeps_fading_bar_opaque(test, 30000, records_pointer_up);
    early_release_keeps_fading_bar_opaque(test, 100000, records_pointer_up);
    early_release_keeps_fading_bar_opaque(test, 100000, records_pointer_cancel);
}

static void hidden_bar_drag_fades_in(ctest_t *test) {
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1900000 - engine.clock);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
    touch(records_pointer_down, 100, 100, 0);
    touch(records_pointer_move, 100, 111, 0);
    CHECK(test, engine.drag.dragging && jui_scroll_bar_shown(&engine, only_scroll(), engine.clock) == 0);
    tick(100000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
}

static void a_mouse_catches_only_the_bar_itself(ctest_t *test) {
    show_bar_at_rest(records_scroll_android);
    tick(300000);
    uint32_t top = thumb_now().start + 5;
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){bar_x, top, clock_now});
    CHECK(test, !engine.drag.thumb && !engine.drag.bar_hold);
    kit_pointer_at(&engine, records_pointer_cancel, (KitPlace){bar_x, top, clock_now});
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){395, top, clock_now});
    CHECK(test, engine.drag.thumb);
}

static uint32_t target_top(void) {
    uint32_t top = thumb_now().start;
    while (jui_engine_target_at(&engine, sdk_point(bar_x, top)) == jui_row_none) {
        top++;
    }
    return top;
}

static void catching_the_bar_starts_no_ripple_under_the_finger(ctest_t *test) {
    show_bar_at_rest(records_scroll_android);
    tick(300000);
    uint32_t top = target_top();
    touch(records_pointer_down, bar_x, top, 0);
    tick(120000);
    CHECK(test, engine.drag.thumb && (engine.effect.flags & jui_effect_live) == 0);
    tick(1000000);
    touch(records_pointer_up, bar_x, top, 0);
    CHECK(test, (engine.effect.flags & jui_effect_live) == 0);
}

static void catching_the_bar_in_a_glide_ends_the_ripple(ctest_t *test) {
    flick_glide(true);
    uint32_t top = target_top();
    touch(records_pointer_down, bar_x, top, 0);
    tick(80000);
    CHECK(test, engine.drag.bar_hold && (engine.effect.flags & jui_effect_held) != 0);
    tick(40000);
    CHECK(test, engine.drag.thumb && (engine.effect.flags & jui_effect_held) == 0);
    tick(1000000);
    touch(records_pointer_up, bar_x, top, 0);
    CHECK(test, (engine.effect.flags & jui_effect_live) == 0 && jui_engine_outbox(&engine).length == 0);
}

typedef struct { uint32_t profile, moment, left; bool down; uint64_t wait; } CatchTry;

static bool try_catch(CatchTry attempt, uint32_t *drift) {
    if (attempt.moment == 0) {
        show_bar_at_rest(attempt.profile);
    } else if (attempt.moment < 3) {
        flick_glide_on(attempt.profile, attempt.moment == 1);
    } else {
        attempt.moment == 3 ? spring_at_top() : spring_at_bottom();
    }
    JuiThumb shown = thumb_now();
    uint32_t top = shown.start + shown.length / 2;
    touch(records_pointer_down, attempt.left, top, 0);
    if (attempt.wait > pull_wait) {
        tick(attempt.wait);
    }
    uint32_t end = attempt.down ? top + 5 : top - 5;
    touch(records_pointer_move, attempt.left, end, attempt.wait > pull_wait ? 0 : attempt.wait);
    bool caught = engine.drag.thumb;
    *drift = distance(thumb_now().start, shown.start);
    touch(records_pointer_up, attempt.left, end, 0);
    return caught;
}

static void check_catch_try(ctest_t *test, CatchTry attempt, bool expect, uint32_t most_drift) {
    uint32_t drift = 0;
    CHECK(test, try_catch(attempt, &drift) == expect);
    CHECK(test, !expect || drift <= most_drift);
}

static void check_catch_moment(ctest_t *test, uint32_t profile, uint32_t moment) {
    bool down = moment == 0 || moment == 1 || moment == 3;
    bool pull_up = moment == 0 || moment == 2 || moment == 4;
    for (uint32_t i = 0; i < 5; i++) {
        uint32_t left = window_width - edge_distances[i];
        check_catch_try(test, (CatchTry){profile, moment, left, true, pull_wait}, down, 3);
        check_catch_try(test, (CatchTry){profile, moment, left, false, pull_wait}, pull_up, 3);
        check_catch_try(test, (CatchTry){profile, moment, left, true, rest_wait}, true, 6);
        check_catch_try(test, (CatchTry){profile, moment, left, false, rest_wait}, true, 6);
    }
}

static void check_catch_matrix(ctest_t *test) {
    for (uint32_t moment = 0; moment < 5; moment++) {
        check_catch_moment(test, records_scroll_ios, moment);
    }
    for (uint32_t moment = 0; moment < 3; moment++) {
        check_catch_moment(test, records_scroll_android, moment);
    }
}

CTEST_SUITE("bar_glide",
            { "check_catch_matrix", check_catch_matrix },
            { "three_quick_flicks_scroll", three_quick_flicks_scroll },
            { "catching_the_bar_in_a_glide_ends_the_ripple", catching_the_bar_in_a_glide_ends_the_ripple },
            { "catching_the_bar_starts_no_ripple_under_the_finger", catching_the_bar_starts_no_ripple_under_the_finger },
            { "a_mouse_catches_only_the_bar_itself", a_mouse_catches_only_the_bar_itself },
            { "caught_during_glide_with_tremble", caught_during_glide_with_tremble },
            { "caught_during_spring_with_tremble", caught_during_spring_with_tremble },
            { "released_before_hold_during_glide", released_before_hold_during_glide },
            { "flick_on_bar_during_glide_scrolls_at_once", flick_on_bar_during_glide_scrolls_at_once },
            { "bar_catchable_while_seen_and_last_100ms", bar_catchable_while_seen_and_last_100ms },
            { "holding_thumb_past_fade_stays_opaque_on_release", holding_thumb_past_fade_stays_opaque_on_release },
            { "drag_off_fading_bar_keeps_full_opacity", drag_off_fading_bar_keeps_full_opacity },
            { "early_release_on_fading_bar_fades_out", early_release_on_fading_bar_fades_out },
            { "hidden_bar_drag_fades_in", hidden_bar_drag_fades_in })
