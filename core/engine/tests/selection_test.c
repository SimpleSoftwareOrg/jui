#include <stdio.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_list,
    slot_item,
    slot_child,
    item_count = 4,
    long_count = 90,
    small_step = 5,
    key_tab = records_key_named_base + records_named_tab,
    key_down = records_key_named_base + records_named_arrow_down,
    key_space = ' '
};

static JuiEngine engine;

static void put_items(const char *mode, uint32_t count) {
    static char path[32];
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_container(&engine, "/picked", records_value_array);
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/items/%u/id", i);
        kit_data_number(&engine, path, 10 + i);
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Row");
    }
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_component(&engine, slot_list, "root", "List");
    kit_template(&engine, slot_list, slot_item, "/items");
    kit_bound(&engine, slot_list, "juiSelection", "/picked");
    kit_text(&engine, slot_list, "juiSelectionMode", mode);
    jui_engine_frame(&engine);
}

static void put_list(const char *mode) {
    put_items(mode, item_count);
}

static uint32_t item_top(uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, slot_list);
    return sdk_top(frame->point[frame->first[list] + index]) + 2;
}

static uint32_t flags_of(uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    uint32_t node = frame->first[kit_node_of(&engine, slot_list)] + index;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node && frame->a11y[i].role == sdk_role_listitem) {
            return frame->a11y[i].flags;
        }
    }
    return 0;
}

static uint32_t picked_count(void) {
    uint32_t list = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), (JuiBytes){(const uint8_t *)"/picked", 7});
    return jui_data_count(&engine.data, list);
}

static void items_announce_their_selection(ctest_t *test) {
    put_list("multiple");
    CHECK_EQ_U64(test, kit_click(&engine, 5, item_top(1)), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK_EQ_U64(test, flags_of(1) & (sdk_a11y_has_selected | sdk_a11y_selected), sdk_a11y_has_selected | sdk_a11y_selected);
    CHECK_EQ_U64(test, flags_of(0) & (sdk_a11y_has_selected | sdk_a11y_selected), sdk_a11y_has_selected);
}

static void single_mode_keeps_one(ctest_t *test) {
    put_list("single");
    kit_click(&engine, 5, item_top(0));
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_down, 5, item_top(2));
    kit_key(&engine, key_space, records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK_EQ_U64(test, kit_key(&engine, key_down, records_modifier_shift), jui_apply_ok);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK(test, (flags_of(1) & sdk_a11y_selected) != 0 || (flags_of(3) & sdk_a11y_selected) != 0);
}

static void selection_writes_stay_out_of_the_undo_history(ctest_t *test) {
    put_list("multiple");
    kit_click(&engine, 5, item_top(2));
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked_count(), 1);
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), 0);
}

static void scroll_past(ctest_t *test, uint32_t steps) {
    uint32_t row = engine.focus.row;
    uint32_t item = engine.focus.item;
    for (uint32_t i = 0; i < steps; i++) {
        kit_scroll(&engine, 5, 50, small_step);
        jui_engine_frame(&engine);
        uint32_t builds = engine.builds;
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, engine.builds, builds + 1);
        CHECK(test, engine.focus.row == row && engine.focus.item == item);
    }
}

static void a_focused_item_above_the_view_costs_no_layout(ctest_t *test) {
    put_items("single", long_count);
    kit_click(&engine, 5, item_top(item_count));
    jui_engine_frame(&engine);
    scroll_past(test, long_count);
}

static void a_focused_child_above_the_view_costs_no_layout(ctest_t *test) {
    uint32_t children[long_count];
    put_list("single");
    for (uint32_t i = 0; i < long_count; i++) {
        children[i] = slot_child + i;
        kit_component(&engine, children[i], "child", "TextField");
    }
    kit_component(&engine, slot_list, "root", "List");
    kit_children(&engine, slot_list, children, long_count);
    jui_engine_frame(&engine);
    kit_click_at(&engine, (KitPlace){5, item_top(1), 1000000});
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_child + 1));
    scroll_past(test, long_count);
}

static void a_scrolled_list_has_its_tab_stop(ctest_t *test) {
    put_items("multiple", long_count);
    for (uint32_t i = 0; i < item_count; i++) {
        kit_scroll(&engine, 5, 50, i == 0 ? INT16_MAX : -100);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, kit_key(&engine, key_tab, 0), jui_apply_ok);
        jui_engine_frame(&engine);
        CHECK(test, engine.focus.row != jui_row_none);
        engine.focus.row = jui_row_none;
        engine.focus.item = jui_row_none;
    }
}

CTEST_SUITE("selection",
            { "a_focused_item_above_the_view_costs_no_layout", a_focused_item_above_the_view_costs_no_layout },
            { "a_focused_child_above_the_view_costs_no_layout", a_focused_child_above_the_view_costs_no_layout },
            { "a_scrolled_list_has_its_tab_stop", a_scrolled_list_has_its_tab_stop },
            { "items_announce_their_selection", items_announce_their_selection },
            { "single_mode_keeps_one", single_mode_keeps_one },
            { "selection_writes_stay_out_of_the_undo_history", selection_writes_stay_out_of_the_undo_history })
