#include <stdio.h>

#include "core/frame/motion.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_label,
    item_total = 200,
    window_width = 400,
    window_height = 200,
    step_time = 16000,
    from_total = 4,
    wait_total = 5,
    long_press = 500000
};

static const uint32_t profiles[] = {records_scroll_ios, records_scroll_android};
static const uint32_t from_edge[from_total] = {5, 12, 20, 28};
static const uint64_t waits[wait_total] = {0, 50000, 100000, 149000, 200000};

static JuiEngine engine;
static char path[32];
static uint64_t clock_now;

static void items_screen(const char *root, uint32_t profile) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, window_width, window_height);
    kit_component(&engine, slot_root, "root", root);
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
    return &engine.frame.scrolls[0];
}

static JuiThumb thumb_now(void) {
    JuiThumb thumb = {0, 0, 0, 0, 0};
    bool shown = jui_scroll_thumb(only_scroll(), &thumb);
    (void)shown;
    return thumb;
}

static void show_bar(const char *root, uint32_t profile) {
    items_screen(root, profile);
    touch(records_pointer_down, 100, 150, step_time);
    touch(records_pointer_move, 100, 120, step_time);
    touch(records_pointer_move, 100, 120, 120000);
    touch(records_pointer_up, 100, 120, step_time);
    tick(step_time);
    jui_engine_outbox_clear(&engine);
}

static void check_pull(ctest_t *test, uint32_t left, uint64_t wait) {
    JuiThumb shown = thumb_now();
    uint32_t top = shown.start + shown.length / 2;
    uint32_t before = only_scroll()->offset;
    touch(records_pointer_down, left, top, step_time);
    tick(0);
    CHECK(test, engine.drag.bar_wide_share > 0);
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

static uint32_t sent_after(uint32_t profile, uint64_t held, uint32_t aside) {
    show_bar("List", profile);
    uint32_t left = window_width - from_edge[3];
    uint32_t top = top_of_target(left);
    touch(records_pointer_down, left, top, step_time);
    tick(held);
    touch(records_pointer_move, left - aside, top, 0);
    touch(records_pointer_up, left - aside, top, 0);
    return jui_engine_outbox(&engine).length;
}

static void a_tap_on_the_bar_presses_what_lies_below(ctest_t *test) {
    for (uint32_t i = 0; i < 2; i++) {
        CHECK(test, sent_after(profiles[i], 60000, 0) > 0);
        CHECK(test, !engine.press.active && !engine.drag.thumb && !engine.drag.pressed);
        CHECK(test, sent_after(profiles[i], 240000, 0) > 0);
        CHECK(test, sent_after(profiles[i], 60000, 3) > 0);
        CHECK_EQ_U64(test, sent_after(profiles[i], 60000, 60), 0);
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
    touch(records_pointer_up, left, top, step_time);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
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

CTEST_SUITE("bar_pull",
            { "a_finger_that_presses_and_pulls_has_the_bar_of_a_list", a_finger_that_presses_and_pulls_has_the_bar_of_a_list },
            { "a_finger_that_presses_and_pulls_has_the_bar_of_a_column", a_finger_that_presses_and_pulls_has_the_bar_of_a_column },
            { "a_tap_on_the_bar_presses_what_lies_below", a_tap_on_the_bar_presses_what_lies_below },
            { "a_bar_that_came_back_to_its_place_presses_nothing", a_bar_that_came_back_to_its_place_presses_nothing },
            { "rows_that_come_while_the_bar_is_held_keep_it", rows_that_come_while_the_bar_is_held_keep_it })
