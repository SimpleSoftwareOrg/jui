#include "core/components/basic/basic.h"
#include "core/frame/names.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_slider,
    slot_hidden,
    slot_item = 3,
    scale = 1000,
    key_tab = records_key_named_base + 3
};

static const uint32_t anchor_word = 2147483648u;

static JuiEngine engine;

static void options_read_as_text(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    CHECK_EQ_U64(test, sdk_option_count(node, jui_basic_slider_label), 2);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_option(jui_basic_slider_label, 1, sdk_option_label)), 4);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_option(jui_basic_slider_label, 0, sdk_option_value)), 3);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_option(jui_basic_slider_label, 2, sdk_option_value)), 0);
    CHECK(test, sdk_text_hash(node, sdk_option(jui_basic_slider_label, 0, sdk_option_value)) !=
                    sdk_text_hash(node, sdk_option(jui_basic_slider_label, 1, sdk_option_value)));
}

static void bound_list_toggles(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    uint32_t red = sdk_option(jui_basic_slider_label, 0, sdk_option_value);
    uint32_t blue = sdk_option(jui_basic_slider_label, 1, sdk_option_value);
    sdk_list_toggle(node, jui_basic_slider_min, red, 0);
    sdk_list_toggle(node, jui_basic_slider_min, blue, 0);
    CHECK_EQ_U64(test, sdk_option_count(node, jui_basic_slider_min), 2);
    CHECK_EQ_U64(test, sdk_list_contains(node, jui_basic_slider_min, red), 1);
    sdk_list_toggle(node, jui_basic_slider_min, red, 0);
    CHECK_EQ_U64(test, sdk_option_count(node, jui_basic_slider_min), 1);
    CHECK_EQ_U64(test, sdk_list_contains(node, jui_basic_slider_min, red), 0);
    CHECK_EQ_U64(test, sdk_list_contains(node, jui_basic_slider_min, blue), 1);
    sdk_list_toggle(node, jui_basic_slider_min, red, 1);
    CHECK_EQ_U64(test, sdk_option_count(node, jui_basic_slider_min), 1);
    CHECK_EQ_U64(test, sdk_list_contains(node, jui_basic_slider_min, red), 1);
    CHECK_EQ_U64(test, sdk_list_contains(node, jui_basic_slider_min, blue), 0);
}

static void listed_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", "Column");
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_text(&engine, "/items/0/name", "One");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static void fill_item_states(uint32_t node, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        JuiItemState state = {engine.frame.row[node], engine.frame.item[node] ^ anchor_word, 1};
        engine.item_states.items[i] = state;
    }
    engine.item_states.count = count;
}

static void item_state_overflow_is_refused(ctest_t *test) {
    listed_screen();
    uint32_t node = kit_node_of(&engine, slot_item);
    fill_item_states(node, jui_item_state_cap - 1);
    sdk_set_state(node, 1);
    CHECK_EQ_U64(test, sdk_state(node), 1);
    CHECK_EQ_U64(test, engine.item_states.dropped, 0);
    sdk_set_state(node, 0);
    fill_item_states(node, jui_item_state_cap);
    sdk_set_state(node, 1);
    CHECK_EQ_U64(test, sdk_state(node), 0);
    CHECK_EQ_U64(test, engine.item_states.dropped, 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 1);
}

static void anchors_are_their_own_word(ctest_t *test) {
    listed_screen();
    uint32_t item = kit_node_of(&engine, slot_item);
    uint32_t root = kit_node_of(&engine, slot_root);
    sdk_set_state(item, 3);
    sdk_set_anchor(item, 7);
    sdk_set_anchor(root, 9);
    CHECK_EQ_U64(test, sdk_state(item), 3);
    CHECK_EQ_U64(test, sdk_anchor(item), 7);
    CHECK_EQ_U64(test, sdk_anchor(root), 9);
    CHECK_EQ_U64(test, sdk_state(root), 0);
    CHECK_EQ_U64(test, sdk_mark(item), 0);
    sdk_set_mark(item, 5);
    CHECK_EQ_U64(test, sdk_mark(item), 5);
    CHECK_EQ_U64(test, sdk_mark(root), 0);
    CHECK_EQ_U64(test, sdk_mark(sdk_node_none), 0);
    CHECK_EQ_U64(test, sdk_anchor(item), 7);
    sdk_set_anchor(item, 0);
    CHECK_EQ_U64(test, sdk_anchor(item), 0);
    CHECK_EQ_U64(test, sdk_anchor(sdk_node_none), 0);
}

static void scaled_numbers_round_trip(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    CHECK_EQ_U64(test, sdk_number(node, jui_basic_slider_value), 0);
    CHECK_EQ_U64(test, sdk_number_scaled(node, jui_basic_slider_value, scale), 250);
    sdk_write_scaled(node, jui_basic_slider_value, 625, scale);
    CHECK_EQ_U64(test, sdk_number_scaled(node, jui_basic_slider_value, scale), 625);
    CHECK_EQ_U64(test, sdk_number_scaled(node, jui_basic_slider_value, 100), 63);
}

static void focus_is_visible_after_keys_only(ctest_t *test) {
    kit_slider_screen(&engine);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    CHECK_EQ_U64(test, sdk_focused(node), 1);
    CHECK_EQ_U64(test, sdk_focus_visible(node), 1);
    JuiRect rect = engine.frame.targets[0].rect;
    kit_click(&engine, sdk_left(rect.point) + 2, sdk_top(rect.point) + 2);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_focused(node), 1);
    CHECK_EQ_U64(test, sdk_focus_visible(node), 0);
}

static void hover_follows_the_pointer(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    JuiRect rect = engine.frame.targets[0].rect;
    kit_pointer(&engine, records_pointer_move, sdk_left(rect.point) + 2, sdk_top(rect.point) + 2);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_hovered(node), 1);
    CHECK_EQ_U64(test, sdk_pressed(node), 0);
    kit_pointer(&engine, records_pointer_down, sdk_left(rect.point) + 2, sdk_top(rect.point) + 2);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_pressed(node), 1);
    kit_pointer(&engine, records_pointer_cancel, 0, 0);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_hovered(node), 0);
    CHECK_EQ_U64(test, sdk_pressed(node), 0);
}

static void checks_report_the_first_failure(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    kit_data_container(&engine, "/options/0/condition", records_value_boolean);
    kit_data_number(&engine, "/options/1/condition", 0);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_check_failed(node, jui_basic_slider_label), 1);
    kit_data_number(&engine, "/options/0/condition", 1);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_check_failed(node, jui_basic_slider_label), 2);
    kit_data_number(&engine, "/options/1/condition", 2);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_check_failed(node, jui_basic_slider_label), 0);
}

static bool note_is(uint32_t index, uint32_t severity, const char *message) {
    const JuiCheckNote *entry = &engine.frame.marks.checks[index];
    JuiBytes text = {engine.frame.text + entry->offset, entry->length};
    return entry->severity == severity && kit_text_is(text, message) != 0;
}

static void warnings_and_hints_do_not_fail_a_check(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    kit_data_container(&engine, "/options/0/condition", records_value_object);
    kit_data_number(&engine, "/options/0/condition/valid", 0);
    kit_data_text(&engine, "/options/0/condition/severity", "warning");
    kit_data_text(&engine, "/options/0/condition/message", "Short but allowed");
    kit_data_container(&engine, "/options/1/condition", records_value_object);
    kit_data_number(&engine, "/options/1/condition/valid", 0);
    kit_data_text(&engine, "/options/1/condition/severity", "info");
    kit_data_text(&engine, "/options/1/message", "Optional");
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_check_failed(node, jui_basic_slider_label), 0);
    CHECK_EQ_U64(test, engine.frame.marks.check_count, 2);
    CHECK(test, note_is(0, jui_severity_warning, "Short but allowed"));
    CHECK(test, note_is(1, jui_severity_info, "Optional"));
    kit_data_text(&engine, "/options/1/condition/severity", "error");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    CHECK_EQ_U64(test, sdk_check_failed(node, jui_basic_slider_label), 2);
}

static void a_node_found_by_its_id(ctest_t *test) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_slider, slot_hidden};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_slider, "asking", "Text");
    kit_text(&engine, slot_slider, "text", "target");
    kit_component(&engine, slot_hidden, "target", "Text");
    kit_text(&engine, slot_hidden, "text", "nobody");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t asking = kit_node_of(&engine, slot_slider);
    uint32_t target = kit_node_of(&engine, slot_hidden);
    CHECK_EQ_U64(test, sdk_node_named(asking, jui_basic_text_text), target);
    CHECK_EQ_U64(test, sdk_node_named(target, jui_basic_text_text), sdk_node_none);
}

static void composing_only_on_the_focused_editor(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_slider);
    engine.focus.row = engine.frame.row[node];
    engine.focus.item = engine.frame.item[node];
    CHECK_EQ_U64(test, sdk_composing(node), 0);
    engine.focus.compose_end = 1;
    CHECK_EQ_U64(test, sdk_composing(node), 1);
    CHECK_EQ_U64(test, sdk_composing(kit_node_of(&engine, slot_hidden)), 0);
}

static void package_rows_enter_the_a11y_table(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_hidden);
    uint32_t entry = sdk_a11y_row(node, 3, 0, sdk_role_row);
    sdk_a11y_row_box(entry, sdk_point(0, 40), sdk_size(200, 32));
    CHECK_EQ_U64(test, entry, engine.frame.a11y_rows.count - 1);
    sdk_a11y_row_text(entry, jui_basic_text_text);
    sdk_a11y_row_position(entry, sdk_axis_vertical, 4, 100000);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, 0, 3);
    sdk_a11y_row_state(entry, sdk_a11y_active);
    const JuiA11yRow *kept = &engine.frame.a11y_rows.rows[entry];
    CHECK_EQ_U64(test, jui_frame_name(&engine, node, kept->text_offset, kept->text_length).length, 4);
    CHECK_EQ_U64(test, kept->down[1], 100000);
    CHECK_EQ_U64(test, kept->across[1], 3);
    sdk_a11y_row_level(entry, 2);
    CHECK_EQ_U64(test, kept->level, 2);
    CHECK_EQ_U64(test, kept->point, sdk_point(0, 40));
    CHECK_EQ_U64(test, kept->flags, sdk_a11y_active);
    uint32_t refused = engine.frame.refused;
    while (sdk_a11y_row(node, 4, 1, sdk_role_cell) != sdk_node_none) {
    }
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, jui_a11y_row_cap);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
    sdk_a11y_row_state(jui_a11y_row_cap, sdk_a11y_selected);
}

static void clip_overflow_is_refused(ctest_t *test) {
    kit_slider_screen(&engine);
    uint32_t node = kit_node_of(&engine, slot_hidden);
    uint32_t refused = engine.frame.refused;
    engine.frame.clip_count = 0;
    for (uint32_t i = 0; i < jui_clip_cap; i++) {
        sdk_clip(node, sdk_point(0, 0), sdk_size(100, 40));
    }
    CHECK_EQ_U64(test, engine.frame.clip_count, jui_clip_cap);
    CHECK_EQ_U64(test, engine.frame.refused, refused);
    sdk_clip(node, sdk_point(0, 0), sdk_size(100, 40));
    CHECK_EQ_U64(test, engine.frame.clip_count, jui_clip_cap);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
}

static void fields_do_not_take_clips(ctest_t *test) {
    static const uint32_t children[] = {slot_slider};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_slider, "field", "TextField");
    kit_text(&engine, slot_slider, "label", "Name");
    kit_text(&engine, slot_slider, "value", "hello");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.clip_count, 0);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

CTEST_SUITE("sdk",
           { "composing_only_on_the_focused_editor", composing_only_on_the_focused_editor },
           { "a_node_found_by_its_id", a_node_found_by_its_id },
           { "package_rows_enter_the_a11y_table", package_rows_enter_the_a11y_table },
           { "clip_overflow_is_refused", clip_overflow_is_refused },
           { "fields_do_not_take_clips", fields_do_not_take_clips },
           { "hover_follows_the_pointer", hover_follows_the_pointer },
           { "checks_report_the_first_failure", checks_report_the_first_failure },
           { "warnings_and_hints_do_not_fail_a_check", warnings_and_hints_do_not_fail_a_check },
           { "options_read_as_text", options_read_as_text },
           { "bound_list_toggles", bound_list_toggles },
           { "item_state_overflow_is_refused", item_state_overflow_is_refused },
           { "anchors_are_their_own_word", anchors_are_their_own_word },
           { "scaled_numbers_round_trip", scaled_numbers_round_trip },
           { "focus_is_visible_after_keys_only", focus_is_visible_after_keys_only })
