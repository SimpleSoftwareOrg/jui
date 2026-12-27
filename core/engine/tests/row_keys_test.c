#include <stdio.h>

#include "core/components/basic/basic.h"
#include "core/frame/scroll.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_third,
    slot_fourth,
    slot_word,
    slot_label,
    slot_group,
    slot_other_group,
    slot_field,
    slot_list,
    slot_detail,
    slot_row,
    slot_detail_row,
    slot_panes,
    slot_menu,
    slot_opener,
    slot_above,
    slot_below,
    button_count = 4,
    menu_catalog = 1,
    menu_hash = 0x51a7d,
    view_width = 400,
    view_height = 200,
    short_height = 48,
    tall_height = 600,
    item_count = 200,
    steps = 40,
    key_tab = records_key_named_base + records_named_tab,
    key_enter = records_key_named_base + records_named_enter,
    key_up = records_key_named_base + records_named_arrow_up,
    key_down = records_key_named_base + records_named_arrow_down,
    key_home = records_key_named_base + records_named_home,
    key_end = records_key_named_base + records_named_end
};

static JuiEngine engine;
static uint32_t taken;
static uint8_t record_buf[128];

static void rows_of(uint32_t slot) {
    static const char key[] = "juiRows";
    RecordsWriter writer;
    records_writer_open(&writer, record_buf, sizeof record_buf, 1);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->number = 1;
    record->key_name = records_writer_tail(&writer, key, sizeof key - 1);
    JuiBytes bytes = {record_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

static void words(uint32_t slot, const char *name, const char *text) {
    kit_component(&engine, slot, name, "Text");
    kit_text(&engine, slot, "text", text);
}

static void button(uint32_t slot, const char *name) {
    kit_component(&engine, slot, name, "Button");
    kit_child_at(&engine, slot, "child", slot_word);
    kit_action(&engine, slot, name, "");
}

static void begin(uint32_t height) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, height);
    words(slot_word, "word", "Row");
    button(slot_first, "first");
    button(slot_second, "second");
    button(slot_third, "third");
    button(slot_fourth, "fourth");
}

static void group(uint32_t slot, const char *kind, const uint32_t *children, uint32_t count) {
    static const char *const names[] = {[slot_root] = "root", [slot_group] = "one", [slot_other_group] = "two",
                                        [slot_above] = "above", [slot_below] = "below"};
    kit_component(&engine, slot, names[slot], kind);
    rows_of(slot);
    kit_children(&engine, slot, children, count);
}

static void column(uint32_t slot, const uint32_t *children, uint32_t count) {
    group(slot, "Column", children, count);
}

static void press(uint32_t usage, uint32_t modifiers) {
    kit_key(&engine, usage, modifiers);
    jui_engine_frame(&engine);
}

static bool on_node(uint32_t node) {
    return engine.focus.row == engine.frame.row[node] && engine.focus.item == engine.frame.item[node];
}

static bool on(uint32_t slot) {
    return on_node(kit_node_of(&engine, slot));
}

static void three_rows(uint32_t height) {
    static const uint32_t three[] = {slot_first, slot_second, slot_third};
    begin(height);
    column(slot_root, three, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static void arrows_home_and_end_move_between_rows(ctest_t *test) {
    three_rows(tall_height);
    CHECK(test, on(slot_first));
    press(key_down, 0);
    CHECK(test, on(slot_second));
    press(key_down, 0);
    CHECK(test, on(slot_third));
    press(key_up, 0);
    CHECK(test, on(slot_second));
    press(key_end, 0);
    CHECK(test, on(slot_third));
    press(key_home, 0);
    CHECK(test, on(slot_first));
    CHECK_EQ_U64(test, engine.focus.keyboard, jui_focus_shown);
}

static void enter_opens_the_row_reached_by_arrow(ctest_t *test) {
    three_rows(tall_height);
    press(key_down, 0);
    jui_engine_outbox_clear(&engine);
    press(key_enter, 0);
    CHECK_EQ_U64(test, engine.action_count, 1);
    CHECK(test, on(slot_second));
}

static int64_t top_seen(uint32_t node) {
    return (int64_t)sdk_top(engine.frame.point[node]) - jui_frame_content_shift(&engine.frame, node).down;
}

static bool seen(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    return top_seen(node) + sdk_height(engine.frame.size[node]) <= short_height;
}

static void a_tall_page(void) {
    static const uint32_t all[] = {slot_above, slot_group, slot_below};
    static const uint32_t two[] = {slot_first, slot_second};
    begin(short_height);
    words(slot_above, "above", "Above");
    words(slot_below, "below", "Below");
    column(slot_group, two, 2);
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, all, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static uint32_t page_at(void) {
    return jui_frame_scrolled(&engine, kit_node_of(&engine, slot_root));
}

static void the_row_reached_is_scrolled_into_view(ctest_t *test) {
    a_tall_page();
    CHECK(test, seen(slot_first));
    uint32_t before = page_at();
    press(key_down, 0);
    CHECK(test, on(slot_second));
    CHECK(test, page_at() > before);
}

static void past_the_last_row_the_page_scrolls(ctest_t *test) {
    a_tall_page();
    uint32_t at = page_at();
    press(key_up, 0);
    CHECK(test, on(slot_first));
    CHECK(test, page_at() < at);
    press(key_home, 0);
    CHECK(test, on(slot_first));
    CHECK_EQ_U64(test, page_at(), 0);
    a_tall_page();
    press(key_down, 0);
    at = page_at();
    press(key_down, 0);
    CHECK(test, on(slot_second));
    CHECK(test, page_at() > at);
}

static void two_groups(const char *kind) {
    static const uint32_t all[] = {slot_group, slot_label, slot_other_group};
    static const uint32_t one[] = {slot_first, slot_second};
    static const uint32_t two[] = {slot_third, slot_fourth};
    begin(tall_height);
    words(slot_label, "label", "Later");
    group(slot_group, kind, one, 2);
    group(slot_other_group, kind, two, 2);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, all, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static void rows_of_two_groups_are_one_way(ctest_t *test) {
    static const char *const kinds[] = {"Column", "List"};
    for (uint32_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        two_groups(kinds[i]);
        press(key_down, 0);
        press(key_down, 0);
        CHECK(test, on(slot_third));
        press(key_up, 0);
        CHECK(test, on(slot_second));
        press(key_end, 0);
        CHECK(test, on(slot_fourth));
        press(key_home, 0);
        CHECK(test, on(slot_first));
    }
}

static void templated(uint32_t list, uint32_t row, const char *items) {
    static char path[32];
    for (uint32_t i = 0; i < item_count; i++) {
        snprintf(path, sizeof path, "%s/%u", items, i);
        kit_data_text(&engine, path, "Row");
    }
    kit_component(&engine, row, items, "Button");
    kit_child_at(&engine, row, "child", slot_word);
    kit_component(&engine, list, items, "List");
    rows_of(list);
    kit_template(&engine, list, row, items);
}

static void long_list(void) {
    static const uint32_t root[] = {slot_list};
    begin(view_height);
    templated(slot_list, slot_row, "/items");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static uint32_t focused_index(void) {
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if ((engine.frame.rows[node] & jui_row_answers) != 0 && on_node(node)) {
            return engine.frame.index[node];
        }
    }
    return jui_row_none;
}

static void a_long_list_is_walked_as_it_is_built(ctest_t *test) {
    long_list();
    CHECK_EQ_U64(test, focused_index(), 0);
    for (uint32_t i = 1; i <= steps; i++) {
        press(key_down, 0);
        CHECK_EQ_U64(test, focused_index(), i);
    }
    press(key_end, 0);
    CHECK(test, focused_index() > steps && focused_index() < item_count - 1);
}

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

static uint32_t holder_of_focus(void) {
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if ((engine.frame.rows[node] & jui_row_answers) != 0 && on_node(node)) {
            return engine.frame.parent[node];
        }
    }
    return jui_row_none;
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
    CHECK(test, on(slot_first));
    press(key_end, 0);
    CHECK(test, on(slot_second));
    press(key_down, 0);
    CHECK(test, on(slot_second));
}

static void a_field_between(void) {
    static const uint32_t three[] = {slot_first, slot_field, slot_second};
    begin(tall_height);
    kit_component(&engine, slot_field, "field", "TextField");
    kit_bound(&engine, slot_field, "value", "/note");
    kit_data_text(&engine, "/note", "a");
    column(slot_root, three, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static bool note_is(const char *want) {
    static const char path[] = "/note";
    JuiBytes where = {(const uint8_t *)path, sizeof path - 1};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), where);
    return kit_text_is(jui_data_text(&engine.data, found), want) != 0;
}

static void a_field_between_rows_keeps_its_keys(ctest_t *test) {
    a_field_between();
    press(key_tab, 0);
    CHECK(test, on(slot_field));
    press(key_home, 0);
    kit_type(&engine, "x");
    press(key_end, 0);
    kit_type(&engine, "b");
    CHECK(test, note_is("xab"));
    press(key_down, 0);
    CHECK(test, on(slot_field));
    press(key_up, 0);
    CHECK(test, on(slot_field));
}

static void the_arrows_pass_over_a_field(ctest_t *test) {
    a_field_between();
    press(key_down, 0);
    CHECK(test, on(slot_second));
    press(key_up, 0);
    CHECK(test, on(slot_first));
}

static void a_disabled_row_is_reached_and_does_nothing(ctest_t *test) {
    three_rows(tall_height);
    kit_bound(&engine, slot_second, "@checks", "/checks");
    kit_data_container(&engine, "/checks", records_value_array);
    kit_data_flag(&engine, "/checks/0/condition", 0);
    jui_engine_frame(&engine);
    press(key_tab, 0);
    CHECK(test, on(slot_second));
    press(key_up, 0);
    press(key_down, 0);
    CHECK(test, on(slot_second));
    jui_engine_outbox_clear(&engine);
    press(key_enter, 0);
    CHECK_EQ_U64(test, engine.action_count, 0);
}

static void a_busy_row_leaves_the_arrows_to_the_page(ctest_t *test) {
    three_rows(tall_height);
    press(key_down, 0);
    kit_bound(&engine, slot_second, "juiBusy", "/busy");
    kit_data_flag(&engine, "/busy", 1);
    jui_engine_frame(&engine);
    press(key_down, 0);
    CHECK(test, on(slot_second));
}

static void arrows_with_a_modifier_do_what_they_did(ctest_t *test) {
    static const uint32_t held[] = {records_modifier_shift, records_modifier_control, records_modifier_alt};
    for (uint32_t i = 0; i < sizeof held / sizeof held[0]; i++) {
        three_rows(tall_height);
        press(key_down, held[i]);
        CHECK(test, on(slot_first));
        press(key_end, held[i]);
        CHECK(test, on(slot_first));
    }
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
    jui_engine_register(&engine, &menus);
    jui_engine_frame(&engine);
}

static void focus_slot(uint32_t slot) {
    for (uint32_t i = 0; i < 2 * button_count && !on(slot); i++) {
        press(key_tab, 0);
    }
}

static void an_open_menu_keeps_the_keys_to_itself(ctest_t *test) {
    open_menu_above_rows();
    focus_slot(slot_first);
    CHECK(test, on(slot_first));
    taken = 0;
    press(key_down, 0);
    CHECK_EQ_U64(test, taken, 1);
    CHECK(test, on(slot_first));
    press(key_up, 0);
    CHECK(test, on(slot_first));
    press(key_home, 0);
    CHECK(test, on(slot_first));
    press(key_end, 0);
    CHECK(test, on(slot_second));
    press(key_end, 0);
    CHECK(test, on(slot_second));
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

CTEST_SUITE("row_keys",
           { "arrows_home_and_end_move_between_rows", arrows_home_and_end_move_between_rows },
           { "enter_opens_the_row_reached_by_arrow", enter_opens_the_row_reached_by_arrow },
           { "the_row_reached_is_scrolled_into_view", the_row_reached_is_scrolled_into_view },
           { "past_the_last_row_the_page_scrolls", past_the_last_row_the_page_scrolls },
           { "rows_of_two_groups_are_one_way", rows_of_two_groups_are_one_way },
           { "a_long_list_is_walked_as_it_is_built", a_long_list_is_walked_as_it_is_built },
           { "a_list_never_leads_into_the_detail", a_list_never_leads_into_the_detail },
           { "a_list_above_rows_keeps_its_own_way", a_list_above_rows_keeps_its_own_way },
           { "rows_side_by_side_keep_to_their_column", rows_side_by_side_keep_to_their_column },
           { "a_field_between_rows_keeps_its_keys", a_field_between_rows_keeps_its_keys },
           { "the_arrows_pass_over_a_field", the_arrows_pass_over_a_field },
           { "a_disabled_row_is_reached_and_does_nothing", a_disabled_row_is_reached_and_does_nothing },
           { "a_busy_row_leaves_the_arrows_to_the_page", a_busy_row_leaves_the_arrows_to_the_page },
           { "arrows_with_a_modifier_do_what_they_did", arrows_with_a_modifier_do_what_they_did },
           { "an_open_menu_keeps_the_keys_to_itself", an_open_menu_keeps_the_keys_to_itself },
           { "a_list_with_a_selection_keeps_its_own_way", a_list_with_a_selection_keeps_its_own_way })
