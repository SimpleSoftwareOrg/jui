#include <string.h>

#include "ctest/ctest.h"
#include "core/components/basic/basic.h"
#include "kit.h"

static JuiEngine engine;
static JuiEngine twin;
static KitBuffer value;
static KitBuffer children;
static KitBuffer items;
static KitBuffer action;

static JuiApplyStatus put_simple(JuiEngine *target, const char *identifier, uint32_t kind, const KitBuffer *first) {
    KitComponent component;
    memset(&component, 0, sizeof component);
    component.identifier = identifier;
    component.kind = kind;
    component.slots[0] = first;
    return kit_put(target, "main", &component);
}

static JuiApplyStatus put_parent(JuiEngine *target, const char *identifier, uint32_t kind, const KitBuffer *list) {
    KitComponent component;
    memset(&component, 0, sizeof component);
    component.identifier = identifier;
    component.kind = kind;
    component.children = list;
    return kit_put(target, "main", &component);
}

static void put_button(JuiEngine *target) {
    static const char *const label[] = {"label"};
    KitComponent component;
    memset(&component, 0, sizeof component);
    kit_reset(&children);
    kit_children(&children, label, 1);
    kit_reset(&action);
    kit_action(&action, "pay", 1);
    kit_action_entry(&action, "total", kit_bound("/total"));
    component.identifier = "pay";
    component.kind = jui_basic_button;
    component.slots[jui_basic_button_action] = &action;
    component.children = &children;
    kit_put(target, "main", &component);
    put_simple(target, "label", jui_basic_text, kit_literal("Pay"));
}

static void put_controls(JuiEngine *target) {
    static const char *const row[] = {"pay", "agree"};
    KitComponent component;
    memset(&component, 0, sizeof component);
    component.identifier = "agree";
    component.kind = jui_basic_check_box;
    component.slots[jui_basic_check_label] = kit_literal("Agree");
    component.slots[jui_basic_check_value] = kit_bound("/agree");
    kit_put(target, "main", &component);
    memset(&component, 0, sizeof component);
    component.identifier = "note";
    component.kind = jui_basic_text_field;
    component.slots[jui_basic_field_value] = kit_bound("/note");
    kit_put(target, "main", &component);
    kit_reset(&children);
    kit_children(&children, row, 2);
    put_parent(target, "controls", jui_basic_row, &children);
    put_button(target);
}

static void put_items(JuiEngine *target, uint32_t count) {
    static const char names[] = "ABCDEFGHIJ";
    char name[2] = {0, 0};
    kit_reset(&items);
    kit_value_open(&items, 'a', count);
    for (uint32_t i = 0; i < count; i++) {
        name[0] = names[i % 10];
        kit_value_open(&items, 'o', 1);
        kit_value_key(&items, "name");
        kit_value_string(&items, name);
    }
    kit_data(target, "main", "/items", &items);
}

static void till(JuiEngine *target, uint32_t count) {
    static const char *const root[] = {"title", "controls", "list", "note"};
    jui_engine_init(target);
    kit_create(target, "main");
    kit_resize(target, 400, 600);
    put_simple(target, "title", jui_basic_text, kit_literal("Till"));
    put_controls(target);
    kit_reset(&children);
    kit_template(&children, "item", "/items");
    put_parent(target, "list", jui_basic_list, &children);
    put_simple(target, "item", jui_basic_text, kit_bound("name"));
    kit_reset(&children);
    kit_children(&children, root, 4);
    put_parent(target, "root", jui_basic_column, &children);
    put_items(target, count);
    jui_engine_frame(target);
}

static uint32_t point_of(const char *identifier) {
    return engine.frame.point[kit_node_of(&engine, identifier)];
}

static uint32_t size_of(const char *identifier) {
    return engine.frame.size[kit_node_of(&engine, identifier)];
}

static void column_places_children(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, point_of("title"), sdk_point(0, 0));
    CHECK_EQ_U64(test, size_of("title"), sdk_size(400, 22));
    CHECK_EQ_U64(test, point_of("controls"), sdk_point(0, 30));
    CHECK_EQ_U64(test, size_of("controls"), sdk_size(400, 32));
    CHECK_EQ_U64(test, point_of("list"), sdk_point(0, 70));
    CHECK_EQ_U64(test, size_of("list"), sdk_size(400, 82));
    CHECK_EQ_U64(test, point_of("note"), sdk_point(0, 160));
    CHECK_EQ_U64(test, size_of("note"), sdk_size(400, 32));
}

static void row_places_children(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, point_of("pay"), sdk_point(0, 30));
    CHECK_EQ_U64(test, size_of("pay"), sdk_size(54, 32));
    CHECK_EQ_U64(test, point_of("label"), sdk_point(15, 35));
    CHECK_EQ_U64(test, point_of("agree"), sdk_point(62, 30));
    CHECK_EQ_U64(test, size_of("agree"), sdk_size(64, 32));
}

static uint32_t find_draw(uint32_t kind, const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == kind && (text == 0 || kit_text_is(jui_engine_draw_text(&engine, draw), text))) {
            return i;
        }
    }
    return UINT32_MAX;
}

static void draws_text_and_boxes(ctest_t *test) {
    till(&engine, 3);
    uint32_t title = find_draw(jui_draw_text, "Till");
    CHECK(test, title != UINT32_MAX);
    CHECK_EQ_U64(test, engine.frame.draws[title].point, sdk_point(0, 0));
    CHECK(test, find_draw(jui_draw_text, "Pay") != UINT32_MAX);
    CHECK(test, find_draw(jui_draw_text, "C") != UINT32_MAX);
    CHECK(test, find_draw(jui_draw_rect, 0) != UINT32_MAX);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, engine.frame.target_count, 3);
}

static uint32_t outbox_word(uint32_t offset) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t word = 0;
    if (offset + 4 <= outbox.length) {
        memcpy(&word, outbox.bytes + offset, 4);
    }
    return word;
}

static int outbox_text(uint32_t offset, const char *text) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    JuiBytes span = {outbox.bytes + offset + 4, outbox_word(offset)};
    return offset + 4 + span.length <= outbox.length && kit_text_is(span, text);
}

static void button_click_emits_action(ctest_t *test) {
    uint32_t tick[] = {1234, 0};
    till(&engine, 3);
    KitBuffer *total = &value;
    kit_reset(total);
    kit_value_number(total, 1250, 2);
    kit_data(&engine, "main", "/total", total);
    kit_input(&engine, jui_record_tick, tick, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, kit_click(&engine, 20, 40), jui_apply_ok);
    JuiBytes outbox = jui_engine_outbox(&engine);
    CHECK(test, outbox.length > 28);
    CHECK_EQ_U64(test, outbox_word(0), outbox.length);
    CHECK_EQ_U64(test, outbox_word(4), jui_record_action);
    CHECK_EQ_U64(test, outbox_word(16), engine.frame.digest);
    CHECK_EQ_U64(test, outbox_word(20), 1234);
    CHECK(test, outbox_text(28, "main"));
    CHECK(test, outbox_text(36, "pay"));
    CHECK(test, outbox_text(47, "pay"));
    CHECK_EQ_U64(test, outbox_word(54), 1);
    CHECK(test, outbox_text(58, "total"));
    CHECK_EQ_U64(test, outbox_word(67), jui_type_number);
    jui_engine_outbox_clear(&engine);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static void press_outside_does_not_act(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_pointer(&engine, jui_pointer_down, 20, 40), jui_apply_ok);
    CHECK_EQ_U64(test, kit_pointer(&engine, jui_pointer_up, 300, 500), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
    CHECK_EQ_U64(test, kit_click(&engine, 300, 500), jui_apply_ok);
    CHECK_EQ_U64(test, jui_engine_outbox(&engine).length, 0);
}

static uint32_t data_flag(const char *path) {
    JuiBytes bytes = {(const uint8_t *)path, (uint32_t)strlen(path)};
    uint32_t node = jui_data_find(&engine.data, jui_data_root(&engine.data, engine.surface), bytes);
    return jui_data_kind(&engine.data, node) == jui_kind_bool ? jui_data_flag(&engine.data, node) : 2;
}

static void check_box_writes_its_binding(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_click(&engine, 70, 40), jui_apply_ok);
    CHECK_EQ_U64(test, data_flag("/agree"), 1);
    CHECK(test, jui_component_dirty(&engine.tables, engine.frame.row[kit_node_of(&engine, "agree")]));
    jui_engine_frame(&engine);
    CHECK(test, find_draw(jui_draw_rect, 0) != UINT32_MAX);
    CHECK_EQ_U64(test, kit_key(&engine, sdk_key_space), jui_apply_ok);
    CHECK_EQ_U64(test, data_flag("/agree"), 0);
}

static JuiBytes data_text(const char *path) {
    JuiBytes bytes = {(const uint8_t *)path, (uint32_t)strlen(path)};
    return jui_data_text(&engine.data, jui_data_find(&engine.data, jui_data_root(&engine.data, engine.surface), bytes));
}

static void field_edits_its_binding(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_click(&engine, 20, 170), jui_apply_ok);
    CHECK_EQ_U64(test, kit_type(&engine, "abc"), jui_apply_ok);
    CHECK(test, kit_text_is(data_text("/note"), "abc"));
    CHECK_EQ_U64(test, kit_key(&engine, sdk_key_left), jui_apply_ok);
    CHECK_EQ_U64(test, kit_key(&engine, sdk_key_backspace), jui_apply_ok);
    CHECK(test, kit_text_is(data_text("/note"), "ac"));
    CHECK_EQ_U64(test, kit_key(&engine, sdk_key_select_all), jui_apply_ok);
    CHECK_EQ_U64(test, kit_type(&engine, "z"), jui_apply_ok);
    CHECK(test, kit_text_is(data_text("/note"), "z"));
    jui_engine_frame(&engine);
    CHECK(test, find_draw(jui_draw_text, "z") != UINT32_MAX);
    CHECK_EQ_U64(test, engine.focus.caret, 1);
}

static void field_handles_utf8(ctest_t *test) {
    uint32_t snowman = 0x2603;
    till(&engine, 3);
    kit_click(&engine, 20, 170);
    CHECK_EQ_U64(test, kit_input(&engine, jui_record_text, &snowman, 1), jui_apply_ok);
    kit_type(&engine, "x");
    CHECK(test, kit_text_is(data_text("/note"), "\xe2\x98\x83x"));
    kit_key(&engine, sdk_key_home);
    kit_key(&engine, sdk_key_delete);
    CHECK(test, kit_text_is(data_text("/note"), "x"));
}

static void tab_moves_focus_in_order(ctest_t *test) {
    till(&engine, 3);
    CHECK_EQ_U64(test, kit_key(&engine, sdk_key_tab), jui_apply_ok);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, "pay")]);
    kit_key(&engine, sdk_key_tab);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, "agree")]);
    kit_key(&engine, sdk_key_tab);
    kit_key(&engine, sdk_key_tab);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, "pay")]);
    kit_key(&engine, sdk_key_back_tab);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, "note")]);
    kit_key(&engine, sdk_key_back_tab);
    kit_key(&engine, sdk_key_back_tab);
    CHECK_EQ_U64(test, kit_key(&engine, sdk_key_enter), jui_apply_ok);
    CHECK(test, jui_engine_outbox(&engine).length > 0);
}

static void list_renders_a_window(ctest_t *test) {
    uint32_t scroll[] = {jui_pointer_scroll, 10, 100, 300};
    till(&engine, 200);
    uint32_t list = kit_node_of(&engine, "list");
    CHECK_EQ_U64(test, engine.frame.count[list], jui_list_window);
    CHECK_EQ_U64(test, engine.frame.item[engine.frame.first[list]], 0);
    CHECK_EQ_U64(test, kit_input(&engine, jui_record_pointer, scroll, 4), jui_apply_ok);
    jui_engine_frame(&engine);
    list = kit_node_of(&engine, "list");
    CHECK_EQ_U64(test, engine.frame.item[engine.frame.first[list]], 10);
    CHECK(test, engine.frame.nodes < jui_list_window + 10);
}

static void same_records_same_digest(ctest_t *test) {
    till(&engine, 3);
    till(&twin, 3);
    CHECK_EQ_U64(test, engine.frame.digest, twin.frame.digest);
    KitBuffer *total = &value;
    kit_reset(total);
    kit_value_string(total, "Q");
    kit_data(&twin, "main", "/items/1/name", total);
    jui_engine_frame(&twin);
    CHECK(test, engine.frame.digest != twin.frame.digest);
    kit_data(&engine, "main", "/items/1/name", total);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.digest, twin.frame.digest);
}

static void bad_records_are_refused(ctest_t *test) {
    uint8_t short_record[8] = {8, 0, 0, 0, 1, 0, 0, 0};
    JuiBytes bytes = {short_record, sizeof short_record};
    jui_engine_init(&engine);
    CHECK_EQ_U64(test, jui_engine_apply(&engine, bytes), jui_apply_malformed);
    CHECK_EQ_U64(test, put_simple(&engine, "title", jui_basic_text, kit_literal("x")), jui_apply_integrity);
    CHECK_EQ_U64(test, kit_input(&engine, 99, 0, 0), jui_apply_unknown_kind);
    CHECK_EQ_U64(test, kit_create(&engine, "main"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_create(&engine, "main"), jui_apply_integrity);
    CHECK_EQ_U64(test, kit_input(&engine, jui_record_key, 0, 0), jui_apply_malformed);
    CHECK_EQ_U64(test, kit_delete(&engine, "main"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_delete(&engine, "main"), jui_apply_integrity);
}

static void unknown_kind_draws_placeholder(ctest_t *test) {
    static const char *const root[] = {"odd"};
    jui_engine_init(&engine);
    kit_create(&engine, "main");
    kit_resize(&engine, 400, 600);
    put_simple(&engine, "odd", 77, 0);
    kit_reset(&children);
    kit_children(&children, root, 1);
    put_parent(&engine, "root", jui_basic_column, &children);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.nodes, 2);
    CHECK_EQ_U64(test, engine.frame.draws[0].style, sdk_box_placeholder);
    CHECK_EQ_U64(test, engine.frame.draws[0].size, sdk_size(400, 32));
}

CTEST_SUITE("engine",
            { "column_places_children", column_places_children },
            { "row_places_children", row_places_children },
            { "draws_text_and_boxes", draws_text_and_boxes },
            { "button_click_emits_action", button_click_emits_action },
            { "press_outside_does_not_act", press_outside_does_not_act },
            { "check_box_writes_its_binding", check_box_writes_its_binding },
            { "field_edits_its_binding", field_edits_its_binding },
            { "field_handles_utf8", field_handles_utf8 },
            { "tab_moves_focus_in_order", tab_moves_focus_in_order },
            { "list_renders_a_window", list_renders_a_window },
            { "same_records_same_digest", same_records_same_digest },
            { "bad_records_are_refused", bad_records_are_refused },
            { "unknown_kind_draws_placeholder", unknown_kind_draws_placeholder })
