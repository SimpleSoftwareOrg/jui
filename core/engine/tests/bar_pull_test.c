#include <stdio.h>

#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_label,
    slot_page,
    slot_sheet,
    slot_cover,
    catalog = 1,
    sheet_hash = 0x5b2213,
    item_total = 200,
    window_width = 400,
    window_height = 200,
    step_time = 16000,
    from_total = 4,
    wait_total = 5,
    long_press = 500000,
    still_slop = 4
};

static const uint32_t profiles[] = {records_scroll_ios, records_scroll_android};
static const uint32_t from_edge[from_total] = {5, 12, 20, 28};
static const uint64_t waits[wait_total] = {0, 50000, 100000, 149000, 200000};

static const uint32_t cover_of[] = {slot_cover};
static uint32_t sheet_layer;
static const char *list_name = "root";
static JuiEngine engine;
static char path[32];
static uint64_t clock_now;

static void sheet_constrain(SdkNode node, SdkSize max) {
    if (sheet_layer == 0 || max == 0) {
        sdk_hide(sdk_child(node, 0));
        return;
    }
    sdk_overlay(sdk_child(node, 0), sheet_layer);
}

static SdkSize sheet_measure(SdkNode node, SdkSize max) {
    (void)node;
    return max != 0 ? sdk_size(1, 1) : 0;
}

static void sheet_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)point;
    (void)size;
    sdk_place(sdk_child(node, 0), sdk_point(0, 0), sdk_size(window_width, window_height));
}

static const SdkComponent components[] = {{sheet_constrain, sheet_measure, sheet_paint, 0, 0}};

static const SdkPackage sheets = {.abi_hash = sdk_abi_hash, .catalog_hash = sheet_hash, .component_count = 1, .components = components};

static void items_screen(const char *root, uint32_t profile) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, window_width, window_height);
    kit_component(&engine, slot_root, list_name, root);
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
    clock_now = 1000000;
    kit_preferences(&engine, records_motion_full, profile);
    kit_tick(&engine, clock_now);
    jui_engine_frame(&engine);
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

static const JuiScroll *only_scroll(void) {
    jui_engine_frame(&engine);
    return &engine.frame.scrolls[engine.frame.scroll_count - 1];
}

static JuiThumb thumb_now(void) {
    JuiThumb thumb = {0, 0, 0, 0, 0};
    bool shown = jui_scroll_thumb(&engine, only_scroll(), &thumb);
    (void)shown;
    return thumb;
}

static void scroll_a_bit(void) {
    touch(records_pointer_down, 100, 150, step_time);
    touch(records_pointer_move, 100, 120, step_time);
    touch(records_pointer_move, 100, 120, 120000);
    touch(records_pointer_up, 100, 120, step_time);
    tick(step_time);
    jui_engine_outbox_clear(&engine);
}

static void show_bar(const char *root, uint32_t profile) {
    items_screen(root, profile);
    scroll_a_bit();
}

static void slow_pull(ctest_t *test, uint32_t profile, uint32_t left) {
    show_bar("List", profile);
    JuiThumb before = thumb_now();
    uint32_t top = before.start + before.length / 2;
    uint32_t offset = only_scroll()->offset;
    touch(records_pointer_down, left, top, step_time);
    for (uint32_t step = 1; step < still_slop; step++) {
        touch(records_pointer_move, left, top + step, step_time);
        CHECK_EQ_U64(test, only_scroll()->offset, offset);
    }
    CHECK(test, engine.drag.thumb && engine.drag.undecided && engine.drag.bar_wide_share > 0);
    uint32_t most = 2 * jui_scroll_limit(only_scroll()) / (before.track - before.length);
    for (uint32_t place = top + still_slop; place < window_height; place++) {
        uint32_t last = only_scroll()->offset;
        touch(records_pointer_move, left, place, step_time);
        CHECK(test, only_scroll()->offset >= last && only_scroll()->offset - last <= most);
        CHECK(test, place > top + still_slop || only_scroll()->offset > last);
    }
    CHECK_EQ_U64(test, only_scroll()->offset, jui_scroll_limit(only_scroll()));
    touch(records_pointer_up, left, window_height - 1, step_time);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void a_slow_pull_starts_without_a_jump_and_reaches_the_end(ctest_t *test) {
    slow_pull(test, profiles[0], window_width - from_edge[0]);
    slow_pull(test, profiles[1], window_width - from_edge[3]);
}

static void check_pull(ctest_t *test, uint32_t left, uint64_t wait) {
    JuiThumb shown = thumb_now();
    uint32_t top = shown.start + shown.length / 2;
    uint32_t before = only_scroll()->offset;
    touch(records_pointer_down, left, top, step_time);
    tick(0);
    CHECK(test, engine.drag.bar_wide_share > 0 && !engine.press.armed);
    CHECK_EQ_U64(test, only_scroll()->offset, before);
    tick(wait);
    touch(records_pointer_move, left, top - 1, 0);
    CHECK(test, engine.drag.thumb && !engine.drag.dragging);
    CHECK(test, only_scroll()->offset <= before);
    touch(records_pointer_move, left, 0, step_time);
    CHECK_EQ_U64(test, only_scroll()->offset, 0);
    touch(records_pointer_move, left, window_height, step_time);
    CHECK_EQ_U64(test, only_scroll()->offset, jui_scroll_limit(only_scroll()));
    CHECK(test, !engine.press.active);
    touch(records_pointer_up, left, window_height, step_time);
    CHECK(test, !engine.drag.thumb && !engine.drag.gliding);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void pull_from_everywhere(ctest_t *test, const char *root, uint32_t profile) {
    for (uint32_t i = 0; i < from_total * wait_total; i++) {
        show_bar(root, profile);
        check_pull(test, window_width - from_edge[i / wait_total], waits[i % wait_total]);
    }
}

static void a_finger_that_presses_and_pulls_has_the_bar_of_a_list(ctest_t *test) {
    pull_from_everywhere(test, "List", profiles[0]);
    pull_from_everywhere(test, "List", profiles[1]);
}

static void a_finger_that_presses_and_pulls_has_the_bar_of_a_column(ctest_t *test) {
    pull_from_everywhere(test, "Column", profiles[0]);
    pull_from_everywhere(test, "Column", profiles[1]);
}

static uint32_t top_of_target(uint32_t left) {
    JuiThumb thumb = thumb_now();
    uint32_t top = thumb.start;
    while (top < thumb.start + thumb.length && jui_engine_target_at(&engine, sdk_point(left, top)) == jui_row_none) {
        top++;
    }
    return top;
}

static uint32_t sent_from(uint32_t left, uint32_t profile, uint64_t held, uint32_t aside) {
    show_bar("List", profile);
    uint32_t top = top_of_target(left);
    touch(records_pointer_down, left, top, step_time);
    tick(held);
    touch(records_pointer_move, left - aside, top, 0);
    touch(records_pointer_up, left - aside, top, 0);
    return jui_engine_outbox(&engine).length;
}

static uint32_t sent_after(uint32_t profile, uint64_t held, uint32_t aside) {
    return sent_from(window_width - from_edge[3], profile, held, aside);
}

static uint32_t sent_after_tremble(uint32_t profile, uint32_t reach, bool back) {
    show_bar("List", profile);
    uint32_t left = window_width - from_edge[2];
    uint32_t top = top_of_target(left) + still_slop;
    touch(records_pointer_down, left, top, step_time);
    for (uint32_t step = 1; step <= reach; step++) {
        touch(records_pointer_move, left, back ? top - step : top + step, step_time);
    }
    touch(records_pointer_up, left, back ? top - reach : top + reach, step_time);
    return jui_engine_outbox(&engine).length;
}

static void a_tap_that_trembles_along_the_bar_presses(ctest_t *test) {
    for (uint32_t i = 0; i < 4; i++) {
        for (uint32_t reach = 1; reach < still_slop; reach++) {
            CHECK(test, sent_after_tremble(profiles[i / 2], reach, i % 2 != 0) > 0);
        }
        CHECK_EQ_U64(test, sent_after_tremble(profiles[i / 2], still_slop, i % 2 != 0), 0);
    }
}

static void page_with_sheet(void) {
    static const uint32_t parts[] = {slot_root, slot_sheet};
    list_name = "list";
    items_screen("List", profiles[0]);
    list_name = "root";
    kit_catalog(&engine, catalog, "https://example.org/sheet.json", sheet_hash);
    kit_number(&engine, slot_root, "weight", 1);
    kit_typed(&engine, slot_sheet, catalog, 0);
    kit_children(&engine, slot_sheet, cover_of, 1);
    kit_component(&engine, slot_cover, "cover", "Button");
    kit_component(&engine, slot_page, "root", "Column");
    kit_children(&engine, slot_page, parts, 2);
    (void)jui_engine_register(&engine, &sheets);
    tick(step_time);
}

static bool caught_under(uint32_t layer) {
    page_with_sheet();
    scroll_a_bit();
    sheet_layer = layer;
    kit_typed(&engine, slot_sheet, catalog, 0);
    kit_children(&engine, slot_sheet, cover_of, 1);
    tick(step_time);
    uint32_t before = only_scroll()->offset;
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, window_width - from_edge[1], top, step_time);
    touch(records_pointer_move, window_width - from_edge[1], window_height - 1, step_time);
    bool caught = engine.drag.thumb || engine.drag.bar_hold || only_scroll()->offset > before;
    touch(records_pointer_up, window_width - from_edge[1], window_height - 1, step_time);
    sheet_layer = 0;
    return caught;
}

static void a_bar_under_an_open_overlay_is_not_caught(ctest_t *test) {
    CHECK(test, caught_under(0));
    CHECK(test, !caught_under(sdk_overlay_modal));
    CHECK(test, !caught_under(sdk_overlay_anchored));
}

static void a_tap_on_the_bar_presses_what_lies_below(ctest_t *test) {
    for (uint32_t i = 0; i < 2; i++) {
        CHECK(test, sent_after(profiles[i], 60000, 0) > 0);
        CHECK(test, !engine.press.active && !engine.drag.thumb && !engine.drag.pressed && !engine.drag.undecided);
        CHECK(test, sent_after(profiles[i], 240000, 0) > 0);
        CHECK(test, sent_after(profiles[i], 60000, 3) > 0);
        CHECK_EQ_U64(test, sent_after(profiles[i], 60000, 60), sent_from(window_width / 2, profiles[i], 60000, 60));
        CHECK_EQ_U64(test, sent_after(profiles[i], long_press + step_time, 0), 0);
    }
}

static void a_bar_that_came_back_to_its_place_presses_nothing(ctest_t *test) {
    show_bar("List", profiles[0]);
    uint32_t left = window_width - from_edge[1];
    uint32_t top = top_of_target(left);
    touch(records_pointer_down, left, top, step_time);
    touch(records_pointer_move, left, top + 4, step_time);
    touch(records_pointer_move, left, top, step_time);
    CHECK(test, engine.drag.thumb && !engine.press.armed);
    touch(records_pointer_up, left, top, step_time);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    CHECK(test, !engine.press.active && engine.focus.row == jui_row_none);
}

static void rows_that_come_while_the_bar_is_held_keep_it(ctest_t *test) {
    show_bar("List", profiles[1]);
    uint32_t left = window_width - from_edge[0];
    uint32_t top = thumb_now().start + 5;
    touch(records_pointer_down, left, top, step_time);
    for (uint32_t i = item_total; i < item_total + 100; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
    tick(step_time);
    touch(records_pointer_move, left, window_height, step_time);
    CHECK(test, engine.drag.thumb);
    CHECK_EQ_U64(test, only_scroll()->offset, jui_scroll_limit(only_scroll()));
    touch(records_pointer_up, left, window_height, step_time);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void spring_subpixel_at(bool at_top) {
    items_screen("List", records_scroll_ios);
    if (!at_top) {
        kit_key(&engine, records_key_named_base + 10, 0);
        kit_scroll(&engine, 100, 100, -40);
    } else {
        kit_scroll(&engine, 100, 100, 40);
    }
    uint32_t start = at_top ? 50 : 150;
    int32_t step = at_top ? 40 : -40;
    touch(records_pointer_down, 100, start, step_time);
    touch(records_pointer_move, 100, (uint32_t)((int32_t)start + step), step_time);
    touch(records_pointer_move, 100, (uint32_t)((int32_t)start + step * 2), step_time);
    touch(records_pointer_up, 100, (uint32_t)((int32_t)start + step * 2), step_time);
    for (uint32_t i = 0; i < 60 && !(engine.drag.springing && engine.drag.over == 0 && engine.drag.spring_place != 0); i++) {
        tick(step_time);
    }
    jui_engine_outbox_clear(&engine);
}

static void check_subpixel_spring_pull(ctest_t *test, bool at_top, bool down, bool expect) {
    spring_subpixel_at(at_top);
    CHECK(test, engine.drag.springing && engine.drag.over == 0);
    CHECK(test, at_top ? engine.drag.spring_place < 0 : engine.drag.spring_place > 0);
    uint32_t top = thumb_now().start + thumb_now().length / 2;
    uint32_t left = window_width - 15;
    touch(records_pointer_down, left, top, 0);
    touch(records_pointer_move, left, down ? top + 5 : top - 5, 8000);
    CHECK(test, engine.drag.thumb == expect);
    touch(records_pointer_up, left, down ? top + 5 : top - 5, 0);
}

static void spring_near_zero_uses_spring_direction(ctest_t *test) {
    check_subpixel_spring_pull(test, true, true, true);
    check_subpixel_spring_pull(test, true, false, false);
    check_subpixel_spring_pull(test, false, false, true);
    check_subpixel_spring_pull(test, false, true, false);
}

static void flick_forward_glide(void) {
    items_screen("List", records_scroll_ios);
    kit_scroll(&engine, 100, 100, 400);
    touch(records_pointer_down, 100, 150, step_time);
    touch(records_pointer_move, 100, 120, step_time);
    touch(records_pointer_move, 100, 90, step_time);
    touch(records_pointer_up, 100, 90, step_time);
    tick(step_time);
    tick(step_time);
}

static uint32_t begin_short_flick(uint32_t left) {
    flick_forward_glide();
    uint32_t top = thumb_now().start + thumb_now().length / 2;
    touch(records_pointer_down, left, top, 0);
    touch(records_pointer_move, left, top - 5, 8000);
    return top;
}

static void check_short_flick_rest_and_reverse(ctest_t *test, uint32_t left) {
    uint32_t top = begin_short_flick(left);
    CHECK(test, !engine.drag.thumb && engine.drag.bar_hold);
    CHECK(test, engine.drag.bar_hold_at != UINT64_MAX);
    tick(110000);
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold);
    touch(records_pointer_up, left, top - 5, 0);
    top = begin_short_flick(left);
    touch(records_pointer_move, left, top + 5, 8000);
    CHECK(test, engine.drag.thumb && !engine.drag.bar_hold);
    touch(records_pointer_up, left, top + 5, 0);
}

static void short_flick_move_keeps_hold_timer_live(ctest_t *test) {
    uint32_t left = window_width - 15;
    check_short_flick_rest_and_reverse(test, left);
    uint32_t top = begin_short_flick(left);
    uint32_t caught = only_scroll()->offset;
    touch(records_pointer_move, left, top - 11, 8000);
    CHECK(test, !engine.drag.thumb && !engine.drag.bar_hold);
    CHECK(test, engine.drag.dragging);
    CHECK_EQ_U64(test, only_scroll()->offset, caught + 1);
    touch(records_pointer_up, left, top - 11, 0);
}

CTEST_SUITE("bar_pull",
            { "spring_near_zero_uses_spring_direction", spring_near_zero_uses_spring_direction },
            { "short_flick_move_keeps_hold_timer_live", short_flick_move_keeps_hold_timer_live },
            { "a_slow_pull_starts_without_a_jump_and_reaches_the_end", a_slow_pull_starts_without_a_jump_and_reaches_the_end },
            { "a_tap_that_trembles_along_the_bar_presses", a_tap_that_trembles_along_the_bar_presses },
            { "a_bar_under_an_open_overlay_is_not_caught", a_bar_under_an_open_overlay_is_not_caught },
            { "a_finger_that_presses_and_pulls_has_the_bar_of_a_list", a_finger_that_presses_and_pulls_has_the_bar_of_a_list },
            { "a_finger_that_presses_and_pulls_has_the_bar_of_a_column", a_finger_that_presses_and_pulls_has_the_bar_of_a_column },
            { "a_tap_on_the_bar_presses_what_lies_below", a_tap_on_the_bar_presses_what_lies_below },
            { "a_bar_that_came_back_to_its_place_presses_nothing", a_bar_that_came_back_to_its_place_presses_nothing },
            { "rows_that_come_while_the_bar_is_held_keep_it", rows_that_come_while_the_bar_is_held_keep_it })
