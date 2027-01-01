#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_go,
    slot_label,
    slot_note,
    slot_level,
    slot_say,
    slot_probe,
    probe_catalog = 1,
    probe_hash = 0xc0de,
    probe_width = 100,
    probe_height = 40,
    edge_width = 10
};

static JuiEngine engine;
static uint32_t probe_role;
static bool probe_parts;
static const uint32_t label_child = slot_label;

static SdkSize probe_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(probe_width, probe_height) : 0;
}

static void probe_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_focus(node, point, size);
    sdk_a11y(node, probe_role, 0);
    sdk_drag_area(node, sdk_point(sdk_left(point) + probe_width - edge_width, sdk_top(point)), sdk_size(edge_width, probe_height));
    if (probe_parts) {
        sdk_hover_takes(node, sdk_left(sdk_hover_point(node)) < probe_width / 2 ? 1 : 0);
    }
}

static uint32_t probe_event(SdkNode node, uint32_t event, uint32_t argument) {
    return node != sdk_node_none && event != sdk_event_scroll && argument != UINT32_MAX ? 1 : 0;
}

static const SdkComponent probe_components[] = {{0, probe_measure, probe_paint, probe_event, 0}};
static const SdkPackage probe_package = {
    .abi_hash = sdk_abi_hash, .catalog_hash = probe_hash, .component_count = 1, .components = probe_components};

static void open_with(const uint32_t *children, uint32_t count) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 400);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, count);
}

static void controls(void) {
    static const uint32_t children[] = {slot_go, slot_note, slot_level, slot_say};
    open_with(children, 4);
    kit_component(&engine, slot_go, "go", "Button");
    kit_children(&engine, slot_go, &label_child, 1);
    kit_action(&engine, slot_go, "go", "/total");
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Go");
    kit_component(&engine, slot_note, "note", "TextField");
    kit_text(&engine, slot_note, "label", "Note");
    kit_bound(&engine, slot_note, "value", "/note");
    kit_component(&engine, slot_level, "level", "Slider");
    kit_number(&engine, slot_level, "max", 100);
    kit_bound(&engine, slot_level, "value", "/level");
    kit_component(&engine, slot_say, "say", "Text");
    kit_text(&engine, slot_say, "text", "Plain");
    jui_engine_frame(&engine);
}

static uint32_t cursor_over(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    SdkPoint point = engine.frame.point[node];
    SdkSize size = engine.frame.size[node];
    kit_pointer(&engine, records_pointer_move, sdk_left(point) + sdk_width(size) / 2, sdk_top(point) + sdk_height(size) / 2);
    jui_engine_frame(&engine);
    return jui_engine_cursor(&engine);
}

static void the_cursor_follows_the_control(ctest_t *test) {
    controls();
    CHECK_EQ_U64(test, jui_engine_cursor(&engine), jui_cursor_default);
    CHECK_EQ_U64(test, cursor_over(slot_go), jui_cursor_pointer);
    CHECK_EQ_U64(test, cursor_over(slot_note), jui_cursor_text);
    CHECK_EQ_U64(test, cursor_over(slot_level), jui_cursor_pointer);
    CHECK_EQ_U64(test, cursor_over(slot_say), jui_cursor_default);
    CHECK_EQ_U64(test, cursor_over(slot_go), jui_cursor_pointer);
    kit_pointer(&engine, records_pointer_cancel, 0, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_cursor(&engine), jui_cursor_default);
}

static void probe(uint32_t role) {
    static const uint32_t children[] = {slot_probe};
    probe_role = role;
    probe_parts = false;
    open_with(children, 1);
    kit_catalog(&engine, probe_catalog, "https://example.org/probe.json", probe_hash);
    kit_typed(&engine, slot_probe, probe_catalog, 0);
    (void)jui_engine_register(&engine, &probe_package);
    jui_engine_frame(&engine);
}

static uint32_t cursor_at(uint32_t phase, uint32_t left, uint32_t top) {
    kit_pointer(&engine, phase, left, top);
    jui_engine_frame(&engine);
    return jui_engine_cursor(&engine);
}

static void a_header_edge_resizes_until_it_is_let_go(ctest_t *test) {
    probe(sdk_role_columnheader);
    CHECK_EQ_U64(test, cursor_at(records_pointer_move, 20, 20), jui_cursor_pointer);
    CHECK_EQ_U64(test, cursor_at(records_pointer_move, probe_width - 2, 20), jui_cursor_column_resize);
    CHECK_EQ_U64(test, cursor_at(records_pointer_down, probe_width - 2, 20), jui_cursor_column_resize);
    CHECK_EQ_U64(test, cursor_at(records_pointer_move, 300, 200), jui_cursor_column_resize);
    CHECK_EQ_U64(test, cursor_at(records_pointer_up, 300, 200), jui_cursor_default);
}

static void a_log_points_only_over_its_bar(ctest_t *test) {
    probe(sdk_role_log);
    CHECK_EQ_U64(test, cursor_at(records_pointer_move, 20, 20), jui_cursor_default);
    CHECK_EQ_U64(test, cursor_at(records_pointer_move, probe_width - 2, 20), jui_cursor_pointer);
    CHECK_EQ_U64(test, cursor_at(records_pointer_move, 20, 20), jui_cursor_default);
}

static void a_part_says_whether_a_press_there_acts(ctest_t *test) {
    static const uint32_t roles[] = {sdk_role_group, sdk_role_button};
    for (uint32_t i = 0; i < sizeof roles / sizeof roles[0]; i++) {
        probe(roles[i]);
        probe_parts = true;
        CHECK_EQ_U64(test, cursor_at(records_pointer_move, 20, 20), jui_cursor_pointer);
        CHECK_EQ_U64(test, cursor_at(records_pointer_move, probe_width - 20, 20), jui_cursor_default);
        CHECK_EQ_U64(test, cursor_at(records_pointer_move, 300, 200), jui_cursor_default);
    }
}

static void every_role_has_its_cursor(ctest_t *test) {
    static const uint32_t pointing[] = {sdk_role_button, sdk_role_link,     sdk_role_checkbox, sdk_role_radio,    sdk_role_switch, sdk_role_tab,
                                        sdk_role_menuitem, sdk_role_option, sdk_role_treeitem, sdk_role_combobox, sdk_role_slider};
    for (uint32_t i = 0; i < sizeof pointing / sizeof pointing[0]; i++) {
        probe(pointing[i]);
        CHECK_EQ_U64(test, cursor_at(records_pointer_move, 20, 20), jui_cursor_pointer);
    }
    static const uint32_t writing[] = {sdk_role_textbox, sdk_role_date_time};
    for (uint32_t i = 0; i < sizeof writing / sizeof writing[0]; i++) {
        probe(writing[i]);
        CHECK_EQ_U64(test, cursor_at(records_pointer_move, 20, 20), jui_cursor_text);
    }
    probe(sdk_role_row);
    CHECK_EQ_U64(test, cursor_at(records_pointer_move, 20, 20), jui_cursor_default);
}

CTEST_SUITE("cursor",
            { "the_cursor_follows_the_control", the_cursor_follows_the_control },
            { "a_header_edge_resizes_until_it_is_let_go", a_header_edge_resizes_until_it_is_let_go },
            { "a_log_points_only_over_its_bar", a_log_points_only_over_its_bar },
            { "every_role_has_its_cursor", every_role_has_its_cursor },
            { "a_part_says_whether_a_press_there_acts", a_part_says_whether_a_press_there_acts })
