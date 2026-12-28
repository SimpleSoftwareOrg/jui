#include <stdio.h>

#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_label,
    item_total = 200,
    bar_x = 370,
    start_time = 1000000,
    step_time = 16000,
    tremble_count = 9,
    key_end = records_key_named_base + 10
};

static const int32_t tremble_x[tremble_count] = {1, -2, 3, -4, 5, -3, 2, -5, 4};
static const int32_t tremble_y[tremble_count] = {-1, 2, -3, 4, -5, 2, -4, 5, -1};

static JuiEngine engine;
static char path[32];
static uint64_t clock_now;

static void items_screen(uint32_t profile) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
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
    bool shown = scroll != 0 && jui_scroll_thumb(scroll, &thumb);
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
    uint32_t next_x = (uint32_t)((int32_t)left + tremble_x[slot]);
    uint32_t next_y = (uint32_t)((int32_t)top + tremble_y[slot]);
    touch(records_pointer_move, next_x, next_y, step_time);
}

static void flick_glide(void) {
    items_screen(records_scroll_ios);
    kit_scroll(&engine, 100, 100, 400);
    touch(records_pointer_down, 100, 150, step_time);
    touch(records_pointer_move, 100, 120, step_time);
    touch(records_pointer_move, 100, 90, step_time);
    touch(records_pointer_up, 100, 90, step_time);
    tick(step_time);
    tick(step_time);
    jui_engine_outbox_clear(&engine);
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
        CHECK(test, engine.drag.bar_hold && !engine.drag.thumb);
        CHECK(test, !engine.drag.dragging && !engine.drag.gliding);
        CHECK_EQ_U64(test, offset_now(), kept);
    }
    tremble(left, top, 0);
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold && !engine.press.active);
}

static void caught_during_glide_with_tremble(ctest_t *test) {
    flick_glide();
    CHECK(test, engine.drag.gliding);
    uint32_t caught = offset_now();
    JuiThumb shown = thumb_now();
    uint32_t top = shown.start + 5;
    touch(records_pointer_down, bar_x, top, step_time);
    CHECK(test, engine.drag.bar_hold && !engine.drag.gliding);
    CHECK(test, !engine.drag.dragging && !engine.press.armed);
    hold_with_tremble(test, bar_x, top, caught);
    touch(records_pointer_move, bar_x, top + 60, step_time);
    CHECK(test, distance(thumb_now().start, shown.start + 60) <= 1);
    CHECK(test, offset_now() > caught + 60);
    touch(records_pointer_up, bar_x, top + 60, step_time);
    CHECK(test, !engine.drag.thumb);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void tremble_spring(ctest_t *test, uint32_t top, int32_t over) {
    for (uint32_t i = 0; i < tremble_count; i++) {
        tremble(bar_x, top, i);
        CHECK(test, engine.drag.bar_hold);
        CHECK(test, !engine.drag.thumb);
        CHECK_EQ_U64(test, (uint64_t)engine.drag.over, (uint64_t)over);
    }
}

static void hold_spring_with_tremble(ctest_t *test, uint32_t top, int32_t over, uint32_t limit) {
    uint32_t start = thumb_now().start;
    touch(records_pointer_down, bar_x, top, step_time);
    CHECK(test, engine.drag.bar_hold);
    CHECK(test, !engine.drag.springing && !engine.drag.dragging && !engine.press.armed);
    tremble_spring(test, top, over);
    tremble(bar_x, top, 0);
    CHECK(test, engine.drag.thumb && !engine.drag.springing);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK(test, offset_now() <= limit && distance(thumb_now().start, start) <= 1);
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void release_spring_early(ctest_t *test, uint32_t top, uint32_t limit) {
    touch(records_pointer_down, bar_x, top, step_time);
    CHECK(test, engine.drag.bar_hold && !engine.drag.springing);
    for (uint32_t i = 0; i < 5; i++) {
        tremble(bar_x, top, i);
    }
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK(test, !engine.drag.thumb && engine.drag.springing);
    for (uint32_t i = 0; i < 200; i++) {
        tick(step_time);
    }
    CHECK(test, !engine.drag.springing);
    CHECK_EQ_U64(test, (uint64_t)engine.drag.over, 0);
    CHECK_EQ_U64(test, offset_now(), limit);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void caught_during_spring_with_tremble(ctest_t *test) {
    spring_at_top();
    CHECK(test, engine.drag.springing && engine.drag.over < 0);
    hold_spring_with_tremble(test, thumb_now().start + 5, engine.drag.over, 0);
    spring_at_top();
    CHECK(test, engine.drag.springing && engine.drag.over < 0);
    release_spring_early(test, thumb_now().start + 5, 0);
    spring_at_bottom();
    uint32_t limit = jui_scroll_limit(only_scroll());
    CHECK(test, engine.drag.springing && engine.drag.over > 0);
    hold_spring_with_tremble(test, thumb_now().start + 5, engine.drag.over, limit);
    spring_at_bottom();
    CHECK(test, engine.drag.springing && engine.drag.over > 0);
    release_spring_early(test, thumb_now().start + 5, limit);
}

static void released_before_hold_during_glide(ctest_t *test) {
    flick_glide();
    CHECK(test, engine.drag.gliding);
    uint32_t caught = offset_now();
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, step_time);
    for (uint32_t i = 0; i < 5; i++) {
        tremble(bar_x, top, i);
    }
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK(test, !engine.drag.thumb && !engine.drag.bar_hold);
    CHECK(test, !engine.drag.gliding && !engine.press.active);
    tick(500000);
    CHECK_EQ_U64(test, offset_now(), caught);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void tremble_before_flick(ctest_t *test, uint32_t top, uint32_t caught) {
    for (uint32_t i = 0; i < 3; i++) {
        tremble(bar_x, top, i);
        CHECK(test, engine.drag.bar_hold && !engine.drag.dragging);
        CHECK_EQ_U64(test, offset_now(), caught);
    }
}

static void flick_past_slop(ctest_t *test, uint32_t top, uint32_t caught, int32_t way) {
    touch(records_pointer_move, bar_x, (uint32_t)((int32_t)top + way * 9), step_time);
    CHECK(test, !engine.drag.bar_hold && engine.drag.dragging && !engine.drag.thumb);
    CHECK_EQ_U64(test, offset_now(), (uint64_t)((int32_t)caught - way));
    touch(records_pointer_move, bar_x, (uint32_t)((int32_t)top + way * 21), step_time);
    CHECK_EQ_U64(test, offset_now(), (uint64_t)((int32_t)caught - way * 13));
    touch(records_pointer_up, bar_x, (uint32_t)((int32_t)top + way * 33), step_time);
}

static void check_bar_flick(ctest_t *test, bool forward) {
    int32_t way = forward ? -1 : 1;
    flick_glide();
    CHECK(test, engine.drag.gliding);
    uint32_t caught = offset_now();
    uint32_t top = thumb_now().start + 10;
    touch(records_pointer_down, bar_x, top, step_time);
    tremble_before_flick(test, top, caught);
    flick_past_slop(test, top, caught, way);
    uint32_t released = offset_now();
    CHECK(test, !engine.drag.thumb && engine.drag.gliding);
    tick(100000);
    CHECK(test, forward ? offset_now() > released : offset_now() < released);
}

static void flick_on_bar_during_glide_scrolls_at_once(ctest_t *test) {
    check_bar_flick(test, true);
    check_bar_flick(test, false);
}

static void rest_move(uint32_t left, uint32_t top, uint64_t wait) {
    tick(wait);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){left, top, clock_now});
}

static void show_bar_at_rest(uint32_t profile) {
    items_screen(profile);
    touch(records_pointer_down, 100, 150, step_time);
    rest_move(100, 135, step_time);
    rest_move(100, 120, step_time);
    rest_move(100, 120, 100000);
    touch(records_pointer_up, 100, 120, step_time);
    tick(0);
    jui_engine_outbox_clear(&engine);
}

static void check_catch_at_idle(ctest_t *test, uint32_t profile, uint64_t idle) {
    show_bar_at_rest(profile);
    tick(engine.drag.moved_at + idle - engine.clock);
    uint32_t before = jui_scroll_bar_shown(&engine, only_scroll(), engine.clock);
    CHECK(test, before > 0);
    CHECK(test, idle < 1200000 || before < jui_scroll_bar_opaque);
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
    static const uint64_t idles[] = {50000, 500000, 990000, 1050000, 1150000, 1205000, 1250000, 1295000};
    for (uint32_t i = 0; i < sizeof idles / sizeof idles[0]; i++) {
        check_catch_at_idle(test, records_scroll_ios, idles[i]);
        check_catch_at_idle(test, records_scroll_android, idles[i]);
    }
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1300000 - engine.clock);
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
    tick(300000);
    tick(1200000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    touch(records_pointer_up, bar_x, top, step_time);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
}

static void drag_off_fading_bar_keeps_full_opacity(ctest_t *test) {
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1250000 - engine.clock);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 42);
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, 0);
    CHECK(test, engine.drag.thumb);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    tick(100000);
    kit_touch_at(&engine, records_pointer_move, (KitPlace){bar_x, top + 9, clock_now});
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold && !engine.drag.dragging);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
}

static void check_fades_out(ctest_t *test) {
    CHECK(test, jui_engine_animating(&engine));
    tick(800000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    tick(250000);
    uint32_t fading = jui_scroll_bar_shown(&engine, only_scroll(), engine.clock);
    CHECK(test, fading > 0 && fading < jui_scroll_bar_opaque);
    tick(300000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
}

static void early_release_keeps_fading_bar_opaque(ctest_t *test, uint64_t hold, uint32_t phase) {
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1250000 - engine.clock);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 42);
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, bar_x, top, 0);
    CHECK(test, engine.drag.thumb);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    tick(hold);
    touch(phase, bar_x, top, 0);
    CHECK(test, !engine.drag.bar_hold && !engine.drag.thumb);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    check_fades_out(test);
}

static void early_release_on_fading_bar_fades_out(ctest_t *test) {
    early_release_keeps_fading_bar_opaque(test, 30000, records_pointer_up);
    early_release_keeps_fading_bar_opaque(test, 100000, records_pointer_up);
    early_release_keeps_fading_bar_opaque(test, 100000, records_pointer_cancel);
}

static void hidden_bar_drag_fades_in(ctest_t *test) {
    show_bar_at_rest(records_scroll_ios);
    tick(engine.drag.moved_at + 1400000 - engine.clock);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
    touch(records_pointer_down, 100, 100, 0);
    touch(records_pointer_move, 100, 109, 0);
    CHECK(test, engine.drag.dragging);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
    tick(100000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
}

static uint32_t widen_at(uint64_t start, uint32_t *reversed) {
    show_bar_at_rest(records_scroll_ios);
    tick(start - engine.clock);
    uint32_t top = thumb_now().start + 5;
    kit_touch_at(&engine, records_pointer_down, (KitPlace){bar_x, top, clock_now});
    tick(0);
    uint32_t first = engine.drag.bar_wide_share;
    kit_touch_at(&engine, records_pointer_up, (KitPlace){bar_x, top, clock_now});
    tick(0);
    *reversed = engine.drag.bar_wide_share;
    return first;
}

static void widen_steps_match_on_even_and_odd_clocks(ctest_t *test) {
    uint32_t even_rev = 0;
    uint32_t odd_rev = 0;
    uint32_t even_first = widen_at(2000000, &even_rev);
    uint32_t odd_first = widen_at(2000001, &odd_rev);
    CHECK_EQ_U64(test, even_first, jui_host_way(JUI_THEME_WAY_OPENS, 1));
    CHECK_EQ_U64(test, odd_first, even_first);
    CHECK_EQ_U64(test, even_rev, jui_motion_full - jui_host_way(JUI_THEME_WAY_OPENS, 3));
    CHECK_EQ_U64(test, odd_rev, even_rev);
    items_screen(records_scroll_desktop);
    clock_now = 16384;
    kit_tick(&engine, clock_now);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){395, 100, clock_now});
    tick(0);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, jui_host_way(JUI_THEME_WAY_OPENS, 1));
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), engine.clock);
}

static uint32_t turned_share(uint32_t frames) {
    items_screen(records_scroll_desktop);
    clock_now = 16384;
    kit_tick(&engine, clock_now);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){395, 100, clock_now});
    tick(0);
    for (uint32_t i = 0; i < frames; i++) {
        tick(96000 / frames);
    }
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){100, 100, clock_now});
    tick(0);
    return engine.drag.bar_wide_share;
}

static void turned_width_does_not_depend_on_the_frames_drawn(ctest_t *test) {
    uint32_t often = turned_share(6);
    CHECK(test, often > 0 && often < jui_motion_full);
    clock_now = 16384;
    items_screen(records_scroll_desktop);
    kit_tick(&engine, clock_now);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){395, 100, clock_now});
    tick(0);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){100, 100, clock_now + 96000});
    tick(96000);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, often);
    CHECK_EQ_U64(test, turned_share(1), often);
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

static void catching_the_bar_starts_no_ripple_under_the_finger(ctest_t *test) {
    show_bar_at_rest(records_scroll_android);
    tick(300000);
    uint32_t top = thumb_now().start;
    while (jui_engine_target_at(&engine, sdk_point(bar_x, top)) == jui_row_none) {
        top++;
    }
    touch(records_pointer_down, bar_x, top, 0);
    tick(120000);
    CHECK(test, engine.drag.thumb && (engine.effect.flags & jui_effect_live) == 0);
    tick(1000000);
    touch(records_pointer_up, bar_x, top, 0);
    CHECK(test, (engine.effect.flags & jui_effect_live) == 0);
}

static void catching_the_bar_in_a_glide_ends_the_ripple(ctest_t *test) {
    flick_glide();
    CHECK(test, engine.drag.gliding);
    uint32_t top = thumb_now().start;
    while (jui_engine_target_at(&engine, sdk_point(bar_x, top)) == jui_row_none) {
        top++;
    }
    touch(records_pointer_down, bar_x, top, 0);
    tick(120000);
    CHECK(test, engine.drag.bar_hold && (engine.effect.flags & jui_effect_held) != 0);
    tick(40000);
    CHECK(test, engine.drag.thumb && (engine.effect.flags & jui_effect_held) == 0);
    tick(1000000);
    CHECK(test, (engine.effect.flags & jui_effect_live) == 0);
    touch(records_pointer_up, bar_x, top, 0);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

CTEST_SUITE("bar_glide",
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
            { "hidden_bar_drag_fades_in", hidden_bar_drag_fades_in },
            { "widen_steps_match_on_even_and_odd_clocks", widen_steps_match_on_even_and_odd_clocks },
            { "turned_width_does_not_depend_on_the_frames_drawn", turned_width_does_not_depend_on_the_frames_drawn })
