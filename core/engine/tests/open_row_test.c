#include <stdio.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_column,
    slot_left,
    slot_right,
    slot_group,
    slot_group_name,
    slot_row,
    slot_label,
    slot_host,
    opening_catalog = 1,
    opening_hash = 0x5eed0b01,
    opening_chosen = 0,
    opening_show = 1
};

static JuiEngine engine;

static void opening_constrain(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) > 0) {
        sdk_constrain(sdk_child(node, 0), max);
    }
}

static SdkSize opening_measure(SdkNode node, SdkSize max) {
    (void)max;
    return sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static void opening_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_number(node, opening_show) != 0) {
        sdk_open_item(node, opening_chosen);
    }
    if (sdk_child_count(node) > 0) {
        sdk_place(sdk_child(node, 0), point, size);
    }
}

static const SdkComponent opening_components[] = {{opening_constrain, opening_measure, opening_paint, 0, 0}};
static const SdkPackage opening_package = {
    .abi_hash = sdk_abi_hash, .catalog_hash = opening_hash, .component_count = 1, .components = opening_components};

static void start_opening(uint32_t width) {
    uint32_t host = slot_host;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_catalog(&engine, opening_catalog, "https://example.org/open.json", opening_hash);
    kit_viewport(&engine, width, 500);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, &host, 1);
    kit_typed(&engine, slot_host, opening_catalog, 0);
    kit_slot_bound(&engine, slot_host, opening_chosen, "/chosen");
    kit_slot_bound(&engine, slot_host, opening_show, "/show");
    kit_data_flag(&engine, "/show", 1);
}

static void define_row(void) {
    kit_component(&engine, slot_row, "row", "Button");
    kit_text(&engine, slot_row, "variant", "borderless");
    kit_child_at(&engine, slot_row, "child", slot_label);
    kit_component(&engine, slot_label, "label", "Text");
    kit_bound(&engine, slot_label, "text", "name");
}

static void put_item_text(const char *base, uint32_t index, const char *field, const char *text) {
    char path[64];
    (void)snprintf(path, sizeof path, "%s/%u/%s", base, index, field);
    kit_data_text(&engine, path, text);
}

static void put_item_number(const char *base, uint32_t index, const char *field, double number) {
    char path[64];
    (void)snprintf(path, sizeof path, "%s/%u/%s", base, index, field);
    kit_data_number(&engine, path, number);
}

static void add_item(const char *base, uint32_t index, const char *key, const char *name) {
    if (key != 0) {
        put_item_text(base, index, "id", key);
    }
    put_item_text(base, index, "name", name);
}

static void rows_screen(uint32_t width) {
    uint32_t child = slot_column;
    start_opening(width);
    kit_children(&engine, slot_host, &child, 1);
    kit_component(&engine, slot_column, "column", "Column");
    kit_bound(&engine, slot_column, "juiRows", "/rows");
    kit_template(&engine, slot_column, slot_row, "/items");
    define_row();
    kit_data_flag(&engine, "/rows", 1);
    kit_data_container(&engine, "/items", records_value_array);
    (void)jui_engine_register(&engine, &opening_package);
}

static uint32_t row_at(uint32_t item) {
    uint32_t row = jui_component_row(&engine.tables, slot_row);
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if (engine.frame.row[node] == row && engine.frame.index[node] == item) {
            return node;
        }
    }
    return jui_row_none;
}

static uint32_t row_under(uint32_t parent_slot, uint32_t item) {
    uint32_t parent = kit_node_of(&engine, parent_slot);
    uint32_t row = jui_component_row(&engine.tables, slot_row);
    for (uint32_t i = 0; i < engine.frame.count[parent]; i++) {
        uint32_t node = engine.frame.first[parent] + i;
        if (engine.frame.row[node] == row && engine.frame.index[node] == item) {
            return node;
        }
    }
    return jui_row_none;
}

static const JuiDraw *rect_of(uint32_t node, uint32_t kind) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->node == node && draw->kind == jui_draw_rect && (draw->style & 0xFF) == kind) {
            return draw;
        }
    }
    return 0;
}

static uint32_t a11y_flags(uint32_t node) {
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        if (engine.frame.a11y[i].node == node) {
            return engine.frame.a11y[i].flags;
        }
    }
    return 0;
}

static bool marked(uint32_t node) {
    return rect_of(node, sdk_box_mark) != 0;
}

static bool current(uint32_t node) {
    return (a11y_flags(node) & sdk_a11y_current) != 0;
}

static void check_none(ctest_t *test, uint32_t count) {
    for (uint32_t item = 0; item < count; item++) {
        uint32_t node = row_under(slot_column, item);
        CHECK(test, !marked(node) && !current(node));
    }
}

static void check_only(ctest_t *test, uint32_t count, uint32_t open) {
    for (uint32_t item = 0; item < count; item++) {
        uint32_t node = row_at(item);
        CHECK(test, node != jui_row_none);
        CHECK_EQ_U64(test, marked(node), item == open);
        CHECK_EQ_U64(test, current(node), item == open);
    }
}

static void only_the_open_row_is_marked(ctest_t *test) {
    rows_screen(400);
    add_item("/items", 0, "a", "Alpha");
    add_item("/items", 1, "b", "Bravo");
    add_item("/items", 2, "c", "Charlie");
    kit_data_text(&engine, "/chosen", "b");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, engine.frame.open_node, kit_node_of(&engine, slot_host));
    check_only(test, 3, 1);
    kit_data_text(&engine, "/chosen", "c");
    jui_engine_frame(&engine);
    check_only(test, 3, 2);
}

static void unknown_or_empty_chosen_marks_none(ctest_t *test) {
    rows_screen(400);
    add_item("/items", 0, "a", "Alpha");
    add_item("/items", 1, "b", "Bravo");
    add_item("/items", 2, "c", "Charlie");
    kit_data_text(&engine, "/chosen", "z");
    jui_engine_frame(&engine);
    check_none(test, 3);
    kit_data_text(&engine, "/chosen", "");
    jui_engine_frame(&engine);
    check_none(test, 3);
}

static void an_item_without_id_uses_its_place(ctest_t *test) {
    rows_screen(400);
    add_item("/items", 0, 0, "Alpha");
    add_item("/items", 1, 0, "Bravo");
    add_item("/items", 2, 0, "Charlie");
    kit_data_text(&engine, "/chosen", "1");
    jui_engine_frame(&engine);
    CHECK(test, !marked(row_at(0)) && marked(row_at(1)) && !marked(row_at(2)));
    CHECK(test, current(row_at(1)) && !current(row_at(2)));
}

static void a_number_id_matches(ctest_t *test) {
    rows_screen(400);
    put_item_number("/items", 0, "id", 10);
    add_item("/items", 0, 0, "Alpha");
    put_item_number("/items", 1, "id", 20);
    add_item("/items", 1, 0, "Bravo");
    put_item_number("/items", 2, "id", 30);
    add_item("/items", 2, 0, "Charlie");
    kit_data_text(&engine, "/chosen", "20");
    jui_engine_frame(&engine);
    CHECK(test, !marked(row_at(0)) && marked(row_at(1)) && !marked(row_at(2)));
    CHECK(test, current(row_at(1)) && !current(row_at(0)));
}

static void group_screen(void) {
    uint32_t child = slot_column;
    uint32_t group_kids[2] = {slot_group_name, slot_row};
    start_opening(400);
    kit_children(&engine, slot_host, &child, 1);
    kit_component(&engine, slot_column, "outer", "Column");
    kit_template(&engine, slot_column, slot_group, "/groups");
    kit_component(&engine, slot_group, "group", "Column");
    kit_bound(&engine, slot_group, "juiRows", "/group_rows");
    kit_component(&engine, slot_group_name, "group_name", "Text");
    kit_bound(&engine, slot_group_name, "text", "name");
    define_row();
    kit_children(&engine, slot_group, group_kids, 2);
    kit_data_flag(&engine, "/group_rows", 1);
    kit_data_container(&engine, "/groups", records_value_array);
    (void)jui_engine_register(&engine, &opening_package);
}

static void a_row_in_a_group_column_is_marked(ctest_t *test) {
    group_screen();
    add_item("/groups", 0, "g0", "Group A");
    add_item("/groups", 1, "g1", "Group B");
    kit_data_text(&engine, "/chosen", "g1");
    jui_engine_frame(&engine);
    CHECK(test, !marked(row_at(0)) && marked(row_at(1)));
    CHECK(test, current(row_at(1)) && !current(row_at(0)));
}

static void two_groups_screen(void) {
    uint32_t child = slot_column;
    uint32_t groups[2] = {slot_left, slot_right};
    start_opening(400);
    kit_children(&engine, slot_host, &child, 1);
    kit_component(&engine, slot_column, "outer", "Column");
    kit_children(&engine, slot_column, groups, 2);
    kit_component(&engine, slot_left, "left", "Column");
    kit_bound(&engine, slot_left, "juiRows", "/left_rows");
    kit_template(&engine, slot_left, slot_row, "/left");
    kit_component(&engine, slot_right, "right", "Column");
    kit_bound(&engine, slot_right, "juiRows", "/right_rows");
    kit_template(&engine, slot_right, slot_row, "/right");
    define_row();
    kit_data_flag(&engine, "/left_rows", 1);
    kit_data_flag(&engine, "/right_rows", 1);
    kit_data_container(&engine, "/left", records_value_array);
    kit_data_container(&engine, "/right", records_value_array);
    (void)jui_engine_register(&engine, &opening_package);
}

static void two_groups_mark_only_the_right_row(ctest_t *test) {
    two_groups_screen();
    add_item("/left", 0, "l0", "Left One");
    add_item("/left", 1, "l1", "Left Two");
    add_item("/right", 0, "r0", "Right One");
    add_item("/right", 1, "r1", "Right Two");
    kit_data_text(&engine, "/chosen", "r0");
    jui_engine_frame(&engine);
    uint32_t left = row_under(slot_left, 0);
    uint32_t right = row_under(slot_right, 0);
    CHECK(test, !marked(left) && marked(right));
    CHECK(test, current(right) && !current(left));
    CHECK(test, !marked(row_under(slot_left, 1)) && !marked(row_under(slot_right, 1)));
}

static void a_disabled_row_is_still_current(ctest_t *test) {
    rows_screen(400);
    add_item("/items", 0, "a", "Alpha");
    add_item("/items", 1, "b", "Bravo");
    add_item("/items", 2, "c", "Charlie");
    kit_bound(&engine, slot_row, "@checks", "/checks");
    kit_data_container(&engine, "/checks", records_value_array);
    kit_data_flag(&engine, "/checks/0/condition", 0);
    kit_data_text(&engine, "/chosen", "b");
    jui_engine_frame(&engine);
    uint32_t open = row_at(1);
    const JuiDraw *ground = rect_of(open, sdk_box_mark);
    CHECK(test, ground != 0);
    if (ground != 0) {
        CHECK(test, ((ground->style >> sdk_variant_shift) & sdk_variant_disabled) != 0);
    }
    CHECK(test, (a11y_flags(open) & (sdk_a11y_disabled | sdk_a11y_current)) == (sdk_a11y_disabled | sdk_a11y_current));
    uint32_t plain = row_at(0);
    const JuiDraw *other = rect_of(plain, sdk_box_button_borderless);
    CHECK(test, other != 0 && ((other->style >> sdk_variant_shift) & sdk_variant_disabled) != 0);
    CHECK(test, !current(plain));
}

static void a_frame_without_open_marks_none(ctest_t *test) {
    rows_screen(400);
    add_item("/items", 0, "a", "Alpha");
    add_item("/items", 1, "b", "Bravo");
    add_item("/items", 2, "c", "Charlie");
    kit_data_text(&engine, "/chosen", "b");
    jui_engine_frame(&engine);
    CHECK(test, marked(row_at(1)));
    kit_data_flag(&engine, "/show", 0);
    jui_engine_frame(&engine);
    check_none(test, 3);
    CHECK_EQ_U64(test, engine.frame.open_node, jui_row_none);
}

CTEST_SUITE("open_row",
            { "only_the_open_row_is_marked", only_the_open_row_is_marked },
            { "unknown_or_empty_chosen_marks_none", unknown_or_empty_chosen_marks_none },
            { "an_item_without_id_uses_its_place", an_item_without_id_uses_its_place },
            { "a_number_id_matches", a_number_id_matches },
            { "a_row_in_a_group_column_is_marked", a_row_in_a_group_column_is_marked },
            { "two_groups_mark_only_the_right_row", two_groups_mark_only_the_right_row },
            { "a_disabled_row_is_still_current", a_disabled_row_is_still_current },
            { "a_frame_without_open_marks_none", a_frame_without_open_marks_none })
