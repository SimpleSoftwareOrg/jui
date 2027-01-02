#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "row_keys_kit.h"

enum {
    button_count = 4,
    menu_catalog = 1,
    menu_hash = 0x51a7d
};

static uint32_t taken;

static void two_panes(void) {
    static const uint32_t panes[] = {slot_list, slot_detail};
    static const uint32_t root[] = {slot_panes};
    begin(view_height);
    templated(slot_list, slot_row, "/list");
    templated(slot_detail, slot_detail_row, "/detail");
    kit_component(&engine, slot_panes, "panes", "Row");
    kit_children(&engine, slot_panes, panes, 2);
    kit_number(&engine, slot_list, "weight", 1);
    kit_number(&engine, slot_detail, "weight", 1);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static void a_list_never_leads_into_the_detail(ctest_t *test) {
    two_panes();
    uint32_t list = kit_node_of(&engine, slot_list);
    CHECK_EQ_U64(test, holder_of_focus(), list);
    for (uint32_t i = 0; i < steps; i++) {
        press(key_down, 0);
        CHECK_EQ_U64(test, holder_of_focus(), list);
    }
    press(key_end, 0);
    CHECK_EQ_U64(test, holder_of_focus(), list);
}

static void a_list_above_rows_keeps_its_own_way(ctest_t *test) {
    static const uint32_t both[] = {slot_list, slot_below};
    static const uint32_t under_it[] = {slot_first, slot_second};
    begin(view_height);
    templated(slot_list, slot_row, "/items");
    column(slot_below, under_it, 2);
    kit_number(&engine, slot_list, "weight", 1);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, both, 2);
    jui_engine_frame(&engine);
    press(key_tab, 0);
    uint32_t list = kit_node_of(&engine, slot_list);
    press(key_end, 0);
    CHECK_EQ_U64(test, holder_of_focus(), list);
}

static void rows_side_by_side_keep_to_their_column(ctest_t *test) {
    static const uint32_t columns[] = {slot_group, slot_other_group};
    static const uint32_t one[] = {slot_first, slot_second};
    static const uint32_t two[] = {slot_third, slot_fourth};
    begin(tall_height);
    column(slot_group, one, 2);
    column(slot_other_group, two, 2);
    kit_number(&engine, slot_group, "weight", 1);
    kit_number(&engine, slot_other_group, "weight", 1);
    kit_component(&engine, slot_root, "root", "Row");
    kit_children(&engine, slot_root, columns, 2);
    jui_engine_frame(&engine);
    press(key_tab, 0);
    CHECK(test, is_on(slot_first));
    press(key_end, 0);
    CHECK(test, is_on(slot_second));
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
}

static uint32_t menu_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool mine = kind == sdk_event_key && argument == sdk_key_down && node != sdk_node_none;
    taken += mine ? 1 : 0;
    return mine ? 1 : 0;
}

static void menu_constrain(SdkNode node, SdkSize max) {
    if (max != 0) {
        sdk_overlay_children(node, sdk_overlay_anchored);
    }
}

static SdkSize menu_measure(SdkNode node, SdkSize max) {
    return max > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static void menu_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size);
    SdkNode panel = sdk_child(node, 1);
    SdkPoint under = sdk_point(sdk_left(point), sdk_top(point) + sdk_height(size));
    sdk_place(panel, under, sdk_child_size(panel));
    sdk_overlay_box(node, under, sdk_child_size(panel), sdk_box_card);
}

static const SdkComponent components[] = {{menu_constrain, menu_measure, menu_paint, menu_event, sdk_value_scrolls_rest}};

static const SdkPackage menus = {.abi_hash = sdk_abi_hash, .catalog_hash = menu_hash, .component_count = 1, .components = components};

static void open_menu_above_rows(void) {
    static const uint32_t root[] = {slot_above, slot_menu, slot_below};
    static const uint32_t menu[] = {slot_opener, slot_group};
    static const uint32_t items[] = {slot_first, slot_second};
    static const uint32_t above[] = {slot_third};
    static const uint32_t below[] = {slot_fourth};
    begin(tall_height);
    column(slot_above, above, 1);
    column(slot_below, below, 1);
    column(slot_group, items, 2);
    words(slot_opener, "opener", "Menu");
    kit_catalog(&engine, menu_catalog, "https://example.org/menus.json", menu_hash);
    kit_typed(&engine, slot_menu, menu_catalog, 0);
    kit_children(&engine, slot_menu, menu, 2);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 3);
    (void)jui_engine_register(&engine, &menus);
    jui_engine_frame(&engine);
}

static void focus_slot(uint32_t slot) {
    for (uint32_t i = 0; i < 2 * button_count && !is_on(slot); i++) {
        press(key_tab, 0);
    }
}

static void an_open_menu_keeps_the_keys_to_itself(ctest_t *test) {
    open_menu_above_rows();
    focus_slot(slot_first);
    CHECK(test, is_on(slot_first));
    taken = 0;
    press(key_down, 0);
    CHECK_EQ_U64(test, taken, 1);
    CHECK(test, is_on(slot_first));
    press(key_up, 0);
    CHECK(test, is_on(slot_first));
    press(key_home, 0);
    CHECK(test, is_on(slot_first));
    press(key_end, 0);
    CHECK(test, is_on(slot_second));
    press(key_end, 0);
    CHECK(test, is_on(slot_second));
}

static void an_open_menu_keeps_home_and_end_within_its_rows(ctest_t *test) {
    open_menu_above_rows();
    focus_slot(slot_second);
    CHECK(test, is_on(slot_second));
    press(key_home, 0);
    CHECK(test, is_on(slot_first));
    press(key_end, 0);
    CHECK(test, is_on(slot_second));
    press(key_end, 0);
    CHECK(test, is_on(slot_second));
}

static uint32_t picked(void) {
    static const char path[] = "/picked/0";
    JuiBytes where = {(const uint8_t *)path, sizeof path - 1};
    return jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), where);
}

static void a_list_with_a_selection_keeps_its_own_way(ctest_t *test) {
    long_list();
    kit_data_container(&engine, "/picked", records_value_array);
    kit_bound(&engine, slot_list, "juiSelection", "/picked");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, picked(), jui_data_none);
    press(key_down, 0);
    CHECK_EQ_U64(test, focused_index(), 1);
    CHECK(test, picked() != jui_data_none);
    press(key_end, 0);
    CHECK_EQ_U64(test, focused_index(), item_count - 1);
}

CTEST_SUITE("row_keys_apart",
           { "a_list_never_leads_into_the_detail", a_list_never_leads_into_the_detail },
           { "a_list_above_rows_keeps_its_own_way", a_list_above_rows_keeps_its_own_way },
           { "rows_side_by_side_keep_to_their_column", rows_side_by_side_keep_to_their_column },
           { "an_open_menu_keeps_the_keys_to_itself", an_open_menu_keeps_the_keys_to_itself },
           { "an_open_menu_keeps_home_and_end_within_its_rows", an_open_menu_keeps_home_and_end_within_its_rows },
           { "a_list_with_a_selection_keeps_its_own_way", a_list_with_a_selection_keeps_its_own_way })
