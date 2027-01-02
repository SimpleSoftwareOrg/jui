#include <stdio.h>

#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root, slot_item, slot_label, item_total = 200, bar_x = 395, touch_x = 370, slack = 3,
    start_time = 1000000, step_time = 8000, rest_time = 50000, early_us = 200000, late_us = 1900000
};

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
    bool shown = scroll != 0 && jui_scroll_thumb(&engine, scroll, &thumb);
    (void)shown;
    return thumb;
}

static uint32_t offset_now(void) {
    const JuiScroll *scroll = only_scroll();
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static void pointer(uint32_t phase, uint32_t left, uint32_t top) {
    clock_now += step_time;
    KitPlace place = {left, top, clock_now};
    if (engine.preferences_record.scroll == records_scroll_desktop) {
        kit_pointer_at(&engine, phase, place);
    } else {
        kit_touch_at(&engine, phase, place);
    }
}

static void tick(uint64_t elapsed) {
    clock_now += elapsed;
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
}

static uint32_t distance(uint32_t first, uint32_t second) {
    return first > second ? first - second : second - first;
}

static void thumb_geometry_follows_the_offset(ctest_t *test) {
    items_screen(records_scroll_desktop);
    JuiThumb thumb = thumb_now();
    CHECK_EQ_U64(test, thumb.track_start, 2);
    CHECK_EQ_U64(test, thumb.track, 196);
    CHECK_EQ_U64(test, thumb.start, 2);
    CHECK_EQ_U64(test, thumb.edge, 398);
    CHECK(test, thumb.length >= 24 && thumb.length < 196);
    kit_key(&engine, records_key_named_base + 10, 0);
    thumb = thumb_now();
    CHECK_EQ_U64(test, thumb.start + thumb.length, 198);
}

static void desktop_thumb_drag_follows_one_to_one(ctest_t *test) {
    items_screen(records_scroll_desktop);
    JuiThumb before = thumb_now();
    uint32_t grab = before.start + 5;
    pointer(records_pointer_down, bar_x, grab);
    CHECK(test, engine.drag.thumb);
    CHECK(test, !engine.press.active);
    for (uint32_t step = 1; step <= 10; step++) {
        pointer(records_pointer_move, bar_x - step * 7, grab + step * 9);
        JuiThumb now = thumb_now();
        CHECK(test, distance(now.start, before.start + step * 9) <= 1);
    }
    uint32_t held = offset_now();
    CHECK(test, held > 0);
    pointer(records_pointer_up, bar_x - 70, grab + 90);
    CHECK(test, !engine.drag.thumb);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    tick(100000);
    CHECK_EQ_U64(test, offset_now(), held);
    CHECK(test, engine.frame.ways.moving);
    tick(200000);
    CHECK(test, !jui_engine_animating(&engine));
}

static void thumb_stops_at_the_ends(ctest_t *test) {
    items_screen(records_scroll_desktop);
    JuiThumb before = thumb_now();
    pointer(records_pointer_down, bar_x, before.start + 2);
    pointer(records_pointer_move, bar_x, 190);
    pointer(records_pointer_move, bar_x, 5000);
    CHECK_EQ_U64(test, offset_now(), jui_scroll_limit(only_scroll()));
    pointer(records_pointer_move, bar_x, 0);
    CHECK_EQ_U64(test, offset_now(), 0);
    pointer(records_pointer_up, bar_x, 0);
}

static void desktop_track_press_pages_toward_it(ctest_t *test) {
    items_screen(records_scroll_desktop);
    pointer(records_pointer_down, bar_x, 190);
    pointer(records_pointer_up, bar_x, 190);
    CHECK_EQ_U64(test, offset_now(), 160);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    pointer(records_pointer_down, bar_x, 190);
    pointer(records_pointer_up, bar_x, 190);
    CHECK_EQ_U64(test, offset_now(), 320);
    pointer(records_pointer_down, bar_x, 3);
    pointer(records_pointer_up, bar_x, 3);
    CHECK_EQ_U64(test, offset_now(), 160);
}

static void desktop_hover_marks_the_bar_not_the_row(ctest_t *test) {
    items_screen(records_scroll_desktop);
    uint32_t row = engine.frame.row[engine.frame.scrolls[0].node];
    pointer(records_pointer_move, bar_x, 100);
    CHECK_EQ_U64(test, engine.drag.bar.row, row);
    CHECK_EQ_U64(test, engine.focus.hover_row, jui_row_none);
    pointer(records_pointer_move, 100, 100);
    CHECK_EQ_U64(test, engine.drag.bar.row, jui_row_none);
    CHECK(test, engine.focus.hover_row != jui_row_none);
}

static void android_holds_the_shown_thumb_but_not_the_track(ctest_t *test) {
    items_screen(records_scroll_android);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
    pointer(records_pointer_down, bar_x - 6, thumb_now().start + 3);
    CHECK(test, !engine.drag.thumb);
    pointer(records_pointer_cancel, bar_x - 6, 5);
    pointer(records_pointer_down, 100, 150);
    pointer(records_pointer_move, 100, 120);
    pointer(records_pointer_move, 100, 100);
    tick(200000);
    pointer(records_pointer_move, 100, 100);
    pointer(records_pointer_up, 100, 100);
    tick(200000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    uint32_t offset = offset_now();
    JuiThumb before = thumb_now();
    pointer(records_pointer_down, bar_x - 6, 190);
    CHECK(test, !engine.drag.thumb);
    CHECK_EQ_U64(test, offset_now(), offset);
    pointer(records_pointer_cancel, bar_x - 6, 190);
    pointer(records_pointer_down, bar_x - 6, before.start + 3);
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold);
    pointer(records_pointer_move, bar_x - 6, before.start + 43);
    CHECK(test, distance(thumb_now().start, before.start + 40 - slack) <= 1);
    pointer(records_pointer_up, bar_x - 6, before.start + 43);
}

static bool late_press_holds(uint32_t since_move) {
    items_screen(records_scroll_android);
    pointer(records_pointer_down, 100, 150);
    pointer(records_pointer_move, 100, 120);
    pointer(records_pointer_move, 100, 100);
    tick(200000);
    pointer(records_pointer_move, 100, 100);
    pointer(records_pointer_up, 100, 100);
    tick(step_time);
    uint64_t moved = clock_now;
    JuiThumb thumb = thumb_now();
    tick(late_us);
    kit_touch_at(&engine, records_pointer_down, (KitPlace){bar_x - 6, thumb.start + 3, moved + since_move});
    return engine.drag.thumb;
}

static void a_press_taken_late_holds_the_bar_that_it_saw(ctest_t *test) {
    CHECK(test, late_press_holds(early_us));
    CHECK(test, !late_press_holds(late_us));
}

static void ios_indicator_shows_only_while_scrolling(ctest_t *test) {
    items_screen(records_scroll_ios);
    const JuiScroll *scroll = only_scroll();
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, scroll, engine.clock), 0);
    pointer(records_pointer_down, 100, 150);
    pointer(records_pointer_move, 100, 120);
    pointer(records_pointer_move, 100, 100);
    tick(50000);
    uint32_t appearing = jui_scroll_bar_shown(&engine, only_scroll(), engine.clock);
    CHECK(test, appearing > 0 && appearing < jui_scroll_bar_opaque);
    tick(100000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    pointer(records_pointer_move, 100, 80);
    pointer(records_pointer_up, 100, 80);
    for (uint32_t i = 0; i < 400 && (engine.drag.gliding || engine.drag.springing); i++) {
        tick(step_time);
    }
    tick(1450000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), jui_scroll_bar_opaque);
    tick(200000);
    uint32_t fading = jui_scroll_bar_shown(&engine, only_scroll(), engine.clock);
    CHECK(test, fading > 0 && fading < jui_scroll_bar_opaque);
    CHECK(test, jui_engine_animating(&engine));
    tick(200000);
    CHECK_EQ_U64(test, jui_scroll_bar_shown(&engine, only_scroll(), engine.clock), 0);
    CHECK(test, !jui_engine_animating(&engine));
}

static void hold_the_indicator(ctest_t *test, uint32_t top) {
    pointer(records_pointer_down, bar_x - 25, top);
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold);
    tick(16000);
    CHECK(test, engine.drag.bar_wide_share > 0 && engine.drag.bar_wide_share < jui_motion_full);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), engine.clock);
}

static void show_bar(uint32_t profile) {
    items_screen(profile);
    pointer(records_pointer_down, 100, 150);
    pointer(records_pointer_move, 100, 120);
    pointer(records_pointer_move, 100, 110);
    tick(rest_time);
    pointer(records_pointer_up, 100, 110);
    tick(200000);
    jui_engine_outbox_clear(&engine);
}

static void show_ios_bar(void) {
    show_bar(records_scroll_ios);
}

static void check_wide_release(ctest_t *test) {
    tick(200000);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, jui_motion_full);
    pointer(records_pointer_up, bar_x - 25, thumb_now().start + 60);
    CHECK(test, !engine.drag.thumb);
    tick(16000);
    CHECK(test, engine.drag.bar_wide_share > 0 && engine.drag.bar_wide_share < jui_motion_full);
    tick(200000);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, 0);
}

static void ios_long_press_on_the_indicator_drags_fast(ctest_t *test) {
    items_screen(records_scroll_ios);
    JuiThumb hidden = thumb_now();
    pointer(records_pointer_down, bar_x, hidden.start + 3);
    tick(400000);
    CHECK(test, !engine.drag.thumb);
    pointer(records_pointer_up, bar_x, hidden.start + 3);
    show_ios_bar();
    JuiThumb shown = thumb_now();
    uint32_t glided = offset_now();
    hold_the_indicator(test, shown.start + 3);
    CHECK(test, !engine.press.active);
    pointer(records_pointer_move, bar_x - 25, shown.start + 63);
    CHECK(test, distance(thumb_now().start, shown.start + 60 - slack) <= 1);
    CHECK(test, offset_now() > glided + 60);
    check_wide_release(test);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void drag_from_end_pad(ctest_t *test, uint32_t from, uint32_t end) {
    uint32_t start = thumb_now().start;
    uint32_t held = offset_now();
    pointer(records_pointer_down, 370, from);
    tick(160000);
    CHECK(test, engine.drag.thumb);
    pointer(records_pointer_move, 370, end);
    CHECK(test, distance(thumb_now().start, start + end - from - slack) <= 1);
    CHECK(test, offset_now() > held);
    pointer(records_pointer_up, 370, end);
}

static void touch_reach_and_thumb_ends(ctest_t *test) {
    show_ios_bar();
    JuiThumb shown = thumb_now();
    CHECK_EQ_U64(test, shown.length, 44);
    pointer(records_pointer_down, 355, shown.start + 3);
    CHECK(test, !engine.drag.thumb && !engine.drag.bar_hold);
    pointer(records_pointer_up, 355, shown.start + 3);
    pointer(records_pointer_down, 356, shown.start + 3);
    CHECK(test, engine.drag.thumb);
    pointer(records_pointer_up, 356, shown.start + 3);
    pointer(records_pointer_down, 358, shown.start + shown.length + 13);
    CHECK(test, !engine.drag.thumb);
    pointer(records_pointer_up, 358, shown.start + shown.length + 13);
    drag_from_end_pad(test, shown.start + shown.length + 11, shown.start + shown.length + 31);
    JuiThumb moved = thumb_now();
    CHECK(test, moved.start >= 13);
    drag_from_end_pad(test, moved.start - 11, moved.start + 9);
}

static void hold_catches_a_bouncing_bar(ctest_t *test) {
    items_screen(records_scroll_ios);
    pointer(records_pointer_down, 100, 50);
    pointer(records_pointer_move, 100, 100);
    pointer(records_pointer_up, 100, 100);
    tick(16000);
    CHECK(test, engine.drag.springing);
    pointer(records_pointer_down, 370, thumb_now().start + 3);
    CHECK(test, engine.drag.bar_hold);
    tick(160000);
    CHECK(test, engine.drag.thumb && !engine.drag.springing && engine.drag.over == 0);
    pointer(records_pointer_up, 370, thumb_now().start + 3);
}

static void desktop_hover_eases_width(ctest_t *test) {
    items_screen(records_scroll_desktop);
    pointer(records_pointer_move, bar_x, 100);
    jui_engine_frame(&engine);
    CHECK(test, engine.drag.bar_wide_share > 0 && engine.drag.bar_wide_share < jui_motion_full);
    tick(200000);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, jui_motion_full);
    pointer(records_pointer_move, 100, 100);
    jui_engine_frame(&engine);
    CHECK(test, engine.drag.bar_wide_share > 0 && engine.drag.bar_wide_share < jui_motion_full);
    tick(200000);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, 0);
}

static uint32_t target_top_on_bar(uint32_t left, uint32_t start, uint32_t length) {
    for (uint32_t top = start; top < start + length; top++) {
        if (jui_engine_target_at(&engine, sdk_point(left, top)) != jui_row_none) {
            return top;
        }
    }
    return start;
}

static void edge_flicks_and_tap(ctest_t *test, uint32_t profile) {
    show_bar(profile);
    uint32_t before = offset_now();
    pointer(records_pointer_down, 355, thumb_now().start + 4);
    pointer(records_pointer_move, 355, thumb_now().start + 24);
    tick(200000);
    CHECK(test, !engine.drag.thumb);
    CHECK(test, offset_now() < before);
    pointer(records_pointer_up, 355, thumb_now().start + 24);
    jui_engine_outbox_clear(&engine);
    JuiThumb shown = thumb_now();
    uint32_t tap = target_top_on_bar(358, shown.start, shown.length);
    pointer(records_pointer_down, 358, tap);
    pointer(records_pointer_up, 358, tap);
    CHECK(test, !engine.drag.thumb);
    CHECK(test, jui_engine_outbox(&engine).length > 0);
}

static void tap_under_strip_at_all_distances(ctest_t *test, uint32_t profile) {
    static const uint32_t widths[5] = {5, 15, 25, 35, 42};
    for (uint32_t i = 0; i < 5; i++) {
        show_bar(profile);
        JuiThumb shown = thumb_now();
        uint32_t left = 400 - widths[i];
        uint32_t tap = target_top_on_bar(left, shown.start, shown.length);
        pointer(records_pointer_down, left, tap);
        pointer(records_pointer_up, left, tap);
        CHECK(test, !engine.drag.thumb && jui_engine_outbox(&engine).length > 0);
    }
}

static void edge_flicks_and_tap_keep_working(ctest_t *test) {
    edge_flicks_and_tap(test, records_scroll_ios);
    edge_flicks_and_tap(test, records_scroll_android);
    tap_under_strip_at_all_distances(test, records_scroll_ios);
    tap_under_strip_at_all_distances(test, records_scroll_android);
}

static void reduced_motion_widens_and_thins_at_once(ctest_t *test) {
    items_screen(records_scroll_android);
    kit_preferences(&engine, records_motion_reduced, records_scroll_android);
    pointer(records_pointer_down, 100, 150);
    pointer(records_pointer_move, 100, 100);
    pointer(records_pointer_up, 100, 100);
    tick(100000);
    pointer(records_pointer_down, 370, thumb_now().start + 3);
    tick(160000);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, jui_motion_full);
    CHECK(test, jui_engine_wake_at(&engine) != engine.clock);
    pointer(records_pointer_up, 370, thumb_now().start + 3);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, 0);
}

static void widening_reverses_and_stops_on_reduced_motion(ctest_t *test) {
    show_ios_bar();
    pointer(records_pointer_down, 370, thumb_now().start + 3);
    tick(160000);
    tick(32000);
    uint32_t mid = engine.drag.bar_wide_share;
    CHECK(test, mid > 0 && mid < jui_motion_full);
    pointer(records_pointer_up, 370, thumb_now().start + 3);
    jui_engine_frame(&engine);
    CHECK(test, engine.drag.bar_wide_share <= mid + 20);
    kit_preferences(&engine, records_motion_reduced, records_scroll_ios);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.drag.bar_wide_share, 0);
    CHECK(test, jui_engine_wake_at(&engine) != engine.clock);
}

static void ios_drag_from_the_indicator_scrolls_the_content(ctest_t *test) {
    items_screen(records_scroll_ios);
    pointer(records_pointer_down, 100, 150);
    pointer(records_pointer_move, 100, 120);
    pointer(records_pointer_up, 100, 120);
    tick(100000);
    JuiThumb shown = thumb_now();
    uint32_t before = offset_now();
    pointer(records_pointer_down, bar_x - 8, shown.start + 40);
    pointer(records_pointer_move, bar_x - 8, shown.start);
    tick(400000);
    CHECK(test, !engine.drag.thumb);
    CHECK(test, offset_now() > before);
    pointer(records_pointer_up, bar_x - 8, shown.start);
}

static uint32_t widen_at(uint64_t start, uint32_t *reversed) {
    show_bar(records_scroll_ios);
    tick(start - engine.clock);
    uint32_t top = thumb_now().start + 5;
    kit_touch_at(&engine, records_pointer_down, (KitPlace){touch_x, top, clock_now});
    tick(0);
    uint32_t first = engine.drag.bar_wide_share;
    kit_touch_at(&engine, records_pointer_up, (KitPlace){touch_x, top, clock_now});
    tick(0);
    *reversed = engine.drag.bar_wide_share;
    return first;
}

static void show_desktop_bar(void) {
    items_screen(records_scroll_desktop);
    clock_now = 16384;
    kit_tick(&engine, clock_now);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){bar_x, 100, clock_now});
    tick(0);
}

static void widen_steps_match_on_even_and_odd_clocks(ctest_t *test) {
    uint32_t even_rev = 0, odd_rev = 0;
    uint32_t even_first = widen_at(2000000, &even_rev);
    uint32_t odd_first = widen_at(2000001, &odd_rev);
    CHECK(test, even_first == jui_host_way(JUI_THEME_WAY_OPENS, 1) && odd_first == even_first);
    CHECK(test, even_rev == jui_motion_full - jui_host_way(JUI_THEME_WAY_OPENS, 3) && odd_rev == even_rev);
    show_desktop_bar();
    CHECK(test, engine.drag.bar_wide_share == jui_host_way(JUI_THEME_WAY_OPENS, 1) && jui_engine_wake_at(&engine) == engine.clock);
}

static uint32_t turned_share(uint32_t frames) {
    show_desktop_bar();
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
    show_desktop_bar();
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){100, 100, clock_now + 96000});
    tick(96000);
    CHECK(test, engine.drag.bar_wide_share == often && turned_share(1) == often);
}

CTEST_SUITE("bar",
           { "widen_steps_match_on_even_and_odd_clocks", widen_steps_match_on_even_and_odd_clocks },
           { "turned_width_does_not_depend_on_the_frames_drawn", turned_width_does_not_depend_on_the_frames_drawn },
           { "thumb_geometry_follows_the_offset", thumb_geometry_follows_the_offset },
           { "desktop_thumb_drag_follows_one_to_one", desktop_thumb_drag_follows_one_to_one },
           { "thumb_stops_at_the_ends", thumb_stops_at_the_ends },
           { "desktop_track_press_pages_toward_it", desktop_track_press_pages_toward_it },
           { "desktop_hover_marks_the_bar_not_the_row", desktop_hover_marks_the_bar_not_the_row },
           { "android_holds_the_shown_thumb_but_not_the_track", android_holds_the_shown_thumb_but_not_the_track },
           { "a_press_taken_late_holds_the_bar_that_it_saw", a_press_taken_late_holds_the_bar_that_it_saw },
           { "ios_indicator_shows_only_while_scrolling", ios_indicator_shows_only_while_scrolling },
           { "ios_long_press_on_the_indicator_drags_fast", ios_long_press_on_the_indicator_drags_fast },
           { "touch_reach_and_thumb_ends", touch_reach_and_thumb_ends },
           { "hold_catches_a_bouncing_bar", hold_catches_a_bouncing_bar },
           { "desktop_hover_eases_width", desktop_hover_eases_width },
           { "edge_flicks_and_tap_keep_working", edge_flicks_and_tap_keep_working },
           { "reduced_motion_widens_and_thins_at_once", reduced_motion_widens_and_thins_at_once },
           { "widening_reverses_and_stops_on_reduced_motion", widening_reverses_and_stops_on_reduced_motion },
           { "ios_drag_from_the_indicator_scrolls_the_content", ios_drag_from_the_indicator_scrolls_the_content })
