#include <stdio.h>

#include "core/engine/engine.h"
#include "core/frame/identity.h"
#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_part,
    slot_other,
    slot_near,
    slot_far,
    item_total = 60,
    column_items = 48,
    more_items = 10,
    first_id = 100,
    uneven_step = 7,
    uneven_parts = 9,
    tall_parts = 12,
    screen_width = 300,
    screen_height = 200,
    far_away = 1000000,
    path_bytes = 48,
    start_time = 1000000,
    move_time = 8000,
    layouts_most = 2,
    scroll_steps_count = 3,
    key_tab = records_key_named_base + records_named_tab
};

static JuiEngine engine;

static const JuiScroll *root_scroll(void) {
    return jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot_root));
}

static void put_button(uint32_t slot, const char *name) {
    kit_component(&engine, slot, name, "Button");
    kit_child_at(&engine, slot, "child", slot_part);
}

static void put_rows_from(uint32_t count, uint32_t tall_index, uint32_t lowest_id) {
    kit_data_length(&engine, "/rows", count);
    for (uint32_t i = 0; i < count; i++) {
        char path[path_bytes];
        snprintf(path, sizeof path, "/rows/%u/id", i);
        kit_data_number(&engine, path, lowest_id + i);
        snprintf(path, sizeof path, "/rows/%u/parts", i);
        kit_data_length(&engine, path, i == tall_index ? tall_parts : 1 + i * uneven_step % uneven_parts);
    }
}

static void put_rows(uint32_t count, uint32_t tall_index) {
    put_rows_from(count, tall_index, first_id);
}

static void rows_with_two_buttons(const char *root, uint32_t count, uint32_t tall_index) {
    static const uint32_t cols[] = {slot_near, slot_other, slot_far};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_part, "part", "Text");
    kit_text(&engine, slot_part, "text", "Part");
    kit_component(&engine, slot_root, "root", root);
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_component(&engine, slot_item, "item", "Column");
    kit_children(&engine, slot_item, cols, 3);
    put_button(slot_near, "first");
    kit_component(&engine, slot_other, "gap", "Column");
    kit_template(&engine, slot_other, slot_part, "parts");
    put_button(slot_far, "second");
    put_rows(count, tall_index);
    jui_engine_frame(&engine);
}

static void items_with_two_buttons(uint32_t count, uint32_t tall_index) {
    rows_with_two_buttons("List", count, tall_index);
}

static uint32_t focused_target(void) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].row == engine.focus.row && frame->targets[i].item == engine.focus.item) {
            return i;
        }
    }
    return UINT32_MAX;
}

static bool target_in_view(uint32_t target) {
    const JuiScroll *scroll = root_scroll();
    int32_t top = (int32_t)sdk_top(engine.frame.targets[target].rect.point) - (int32_t)(sdk_top(scroll->rect.point) + scroll->remainder);
    int32_t height = (int32_t)sdk_height(engine.frame.targets[target].rect.size);
    int32_t view = (int32_t)sdk_height(scroll->rect.size);
    return height <= view ? top >= 0 && top + height <= view : top < view && top + height > 0;
}

static bool focused_in_view(void) {
    uint32_t target = focused_target();
    return target != UINT32_MAX && target_in_view(target);
}

static uint32_t press_tab(bool backward) {
    uint32_t builds = engine.builds;
    kit_key(&engine, key_tab, backward ? records_modifier_shift : 0);
    jui_engine_frame(&engine);
    return engine.builds - builds;
}

static void scroll_by_wheel(int32_t delta) {
    const JuiScroll *scroll = root_scroll();
    kit_scroll(&engine, sdk_left(scroll->rect.point) + 1, sdk_top(scroll->rect.point) + 1, delta);
    jui_engine_frame(&engine);
}

static void tab_into_held_above(ctest_t *test, int32_t distance, bool backward) {
    items_with_two_buttons(item_total, item_total);
    CHECK(test, press_tab(false) <= layouts_most);
    CHECK(test, press_tab(false) <= layouts_most);
    CHECK(test, press_tab(false) <= layouts_most);
    if (backward) {
        CHECK(test, press_tab(false) <= layouts_most);
    }
    uint32_t expected_item = engine.focus.item;
    scroll_by_wheel(distance);
    CHECK_EQ_U64(test, engine.focus.item, expected_item);
    CHECK(test, press_tab(backward) <= layouts_most);
    CHECK_EQ_U64(test, engine.focus.item, expected_item);
    CHECK(test, focused_in_view());
}

static void tab_to_control_in_held_item_above_reveals_it(ctest_t *test) {
    static const int32_t distances[scroll_steps_count] = {600, 900, 1500};
    for (uint32_t i = 0; i < scroll_steps_count; i++) {
        tab_into_held_above(test, distances[i], false);
        tab_into_held_above(test, distances[i], true);
    }
}

static void touch_swipe(void) {
    uint64_t time = start_time;
    kit_touch_at(&engine, records_pointer_down, (KitPlace){100, 190, time});
    for (uint32_t i = 1; i <= more_items; i++) {
        time += move_time;
        kit_touch_at(&engine, records_pointer_move, (KitPlace){100, 190 - i * 18, time});
        jui_engine_frame(&engine);
    }
    kit_touch_at(&engine, records_pointer_up, (KitPlace){100, 10, time});
    for (uint32_t i = 0; i < 60 && root_scroll()->offset < 600; i++) {
        time += move_time;
        kit_tick(&engine, time);
        jui_engine_frame(&engine);
    }
}

static void touch_swipe_then_tab_reveals_held_item_on_first_frame(ctest_t *test) {
    items_with_two_buttons(item_total, item_total);
    CHECK(test, press_tab(false) <= layouts_most);
    uint32_t expected_item = engine.focus.item;
    touch_swipe();
    CHECK(test, engine.drag.gliding);
    CHECK(test, root_scroll()->offset >= 600);
    CHECK(test, press_tab(false) <= layouts_most);
    CHECK(test, !engine.drag.gliding);
    CHECK_EQ_U64(test, engine.focus.item, expected_item);
    CHECK(test, focused_in_view());
}

static void tab_to_control_in_held_item_below_reveals_it(ctest_t *test) {
    items_with_two_buttons(item_total, item_total);
    scroll_by_wheel(far_away);
    kit_click(&engine, 1, screen_height - 1);
    jui_engine_frame(&engine);
    uint32_t expected_item = engine.focus.item;
    scroll_by_wheel(-far_away);
    CHECK_EQ_U64(test, engine.focus.item, expected_item);
    CHECK(test, press_tab(true) <= layouts_most);
    CHECK_EQ_U64(test, engine.focus.item, expected_item);
    CHECK(test, focused_in_view());
}

static void tall_held_item_reveals_control_below_fold(ctest_t *test) {
    items_with_two_buttons(item_total, 1);
    CHECK(test, press_tab(false) <= layouts_most);
    CHECK(test, press_tab(false) <= layouts_most);
    CHECK(test, press_tab(false) <= layouts_most);
    uint32_t expected_item = engine.focus.item;
    scroll_by_wheel(1500);
    CHECK_EQ_U64(test, engine.focus.item, expected_item);
    CHECK(test, press_tab(false) <= layouts_most);
    CHECK_EQ_U64(test, engine.focus.item, expected_item);
    CHECK(test, focused_in_view());
}

static uint32_t shown_button_not_held(uint32_t held_item) {
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        if (engine.frame.targets[i].item != held_item && target_in_view(i)) {
            return i;
        }
    }
    return UINT32_MAX;
}

static void a_control_of_another_item_does_not_go_to_the_held_one(ctest_t *test) {
    items_with_two_buttons(item_total, item_total);
    CHECK(test, press_tab(false) <= layouts_most);
    CHECK(test, press_tab(false) <= layouts_most);
    uint32_t held_item = engine.focus.item;
    scroll_by_wheel(1500);
    uint32_t before = root_scroll()->offset;
    uint32_t target = shown_button_not_held(held_item);
    CHECK(test, target != UINT32_MAX);
    if (target != UINT32_MAX) {
        kit_a11y(&engine, jui_frame_identity(&engine.frame, engine.frame.targets[target].node), records_a11y_activate);
        jui_engine_frame(&engine);
        CHECK(test, engine.focus.item != held_item);
        CHECK(test, focused_in_view());
        CHECK(test, root_scroll()->offset + screen_height > before);
    }
}

static void a_kept_item_past_those_of_a_column_comes_into_view(ctest_t *test) {
    rows_with_two_buttons("Column", column_items, column_items);
    scroll_by_wheel(far_away);
    press_tab(true);
    uint32_t kept_item = engine.focus.item;
    CHECK(test, focused_in_view());
    put_rows_from(column_items + 1, column_items + 1, first_id - 1);
    jui_engine_frame(&engine);
    scroll_by_wheel(-600);
    CHECK_EQ_U64(test, engine.focus.item, kept_item);
    CHECK(test, !focused_in_view());
    press_tab(true);
    CHECK(test, focused_in_view());
}

CTEST_SUITE("reveal_held",
            { "tab_to_control_in_held_item_above_reveals_it", tab_to_control_in_held_item_above_reveals_it },
            { "touch_swipe_then_tab_reveals_held_item_on_first_frame", touch_swipe_then_tab_reveals_held_item_on_first_frame },
            { "tab_to_control_in_held_item_below_reveals_it", tab_to_control_in_held_item_below_reveals_it },
            { "tall_held_item_reveals_control_below_fold", tall_held_item_reveals_control_below_fold },
            { "a_control_of_another_item_does_not_go_to_the_held_one", a_control_of_another_item_does_not_go_to_the_held_one },
            { "a_kept_item_past_those_of_a_column_comes_into_view", a_kept_item_past_those_of_a_column_comes_into_view })
