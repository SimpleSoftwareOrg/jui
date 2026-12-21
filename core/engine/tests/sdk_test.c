#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/window.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_slider,
    slot_hidden,
    slot_item = 3,
    fake_row = 100000,
    scale = 1000,
    too_many = 300,
    key_tab = records_key_named_base + 3
};

static JuiEngine engine;

static void slider_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_slider, slot_hidden};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_slider, "slider", "Slider");
    kit_bound(&engine, slot_slider, "label", "/options");
    kit_bound(&engine, slot_slider, "value", "/level");
    kit_bound(&engine, slot_slider, "min", "/chosen");
    kit_component(&engine, slot_hidden, "hidden", "Text");
    kit_text(&engine, slot_hidden, "text", "Gone");
    kit_data_container(&engine, "/options", records_value_array);
    kit_data_text(&engine, "/options/0/label", "Red");
    kit_data_text(&engine, "/options/0/value", "red");
    kit_data_text(&engine, "/options/1/label", "Blue");
    kit_data_text(&engine, "/options/1/value", "blue");
    kit_data_number(&engine, "/level", 0.25);
    kit_data_container(&engine, "/chosen", records_value_array);
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static void options_read_as_text(ctest_t *test) {
    slider_screen();
    uint32_t node = kit_node_of(&engine, slot_slider);
    CHECK_EQ_U64(test, sdk_option_count(node, jui_basic_slider_label), 2);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_option(jui_basic_slider_label, 1, sdk_option_label)), 4);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_option(jui_basic_slider_label, 0, sdk_option_value)), 3);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_option(jui_basic_slider_label, 2, sdk_option_value)), 0);
    CHECK(test, sdk_text_hash(node, sdk_option(jui_basic_slider_label, 0, sdk_option_value)) !=
                    sdk_text_hash(node, sdk_option(jui_basic_slider_label, 1, sdk_option_value)));
}

static void bound_list_toggles(ctest_t *test) {
    slider_screen();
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

static void fill_item_states(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        JuiItemState state = {fake_row + i, 0, 1};
        engine.item_states.items[i] = state;
    }
    engine.item_states.count = count;
}

static void item_state_overflow_is_refused(ctest_t *test) {
    listed_screen();
    uint32_t node = kit_node_of(&engine, slot_item);
    fill_item_states(jui_item_state_cap - 1);
    sdk_set_state(node, 1);
    CHECK_EQ_U64(test, sdk_state(node), 1);
    CHECK_EQ_U64(test, engine.item_states.dropped, 0);
    sdk_set_state(node, 0);
    fill_item_states(jui_item_state_cap);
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
    sdk_set_anchor(item, 0);
    CHECK_EQ_U64(test, sdk_anchor(item), 0);
    CHECK_EQ_U64(test, sdk_anchor(sdk_node_none), 0);
}

static void scaled_numbers_round_trip(ctest_t *test) {
    slider_screen();
    uint32_t node = kit_node_of(&engine, slot_slider);
    CHECK_EQ_U64(test, sdk_number(node, jui_basic_slider_value), 0);
    CHECK_EQ_U64(test, sdk_number_scaled(node, jui_basic_slider_value, scale), 250);
    sdk_write_scaled(node, jui_basic_slider_value, 625, scale);
    CHECK_EQ_U64(test, sdk_number_scaled(node, jui_basic_slider_value, scale), 625);
    CHECK_EQ_U64(test, sdk_number_scaled(node, jui_basic_slider_value, 100), 63);
}

static void focus_is_visible_after_keys_only(ctest_t *test) {
    slider_screen();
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
    slider_screen();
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
    slider_screen();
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
    slider_screen();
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

static void put_text(const char *text) {
    sdk_scratch_clear();
    for (const char *cursor = text; *cursor != 0; cursor++) {
        uint32_t used = sdk_scratch_put((uint8_t)*cursor);
        (void)used;
    }
}

static bool text_at(const char *where, const char *text) {
    JuiBytes path = {(const uint8_t *)where, (uint32_t)strlen(where)};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    return found != jui_data_none && kit_text_is(jui_data_text(&engine.data, found), text) != 0;
}

static bool level_is(const char *text) {
    JuiBytes path = {(const uint8_t *)"/level", 6};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    return found != jui_data_none && kit_text_is(jui_data_text(&engine.data, found), text) != 0;
}

static void packages_read_bytes_and_row_fields(ctest_t *test) {
    slider_screen();
    uint32_t node = kit_node_of(&engine, slot_slider);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    CHECK_EQ_U64(test, sdk_text_byte(text, jui_basic_text_text, 0), 'G');
    CHECK_EQ_U64(test, sdk_text_byte(text, jui_basic_text_text, 4), sdk_byte_end);
    put_text("label");
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_ref_scratch), 5);
    kit_text(&engine, slot_hidden, "text", "label");
    jui_frame_enter(&engine);
    sdk_row_key(text, jui_basic_text_text);
    uint32_t blue = sdk_row_field(node, jui_basic_slider_label, 1);
    uint32_t missing = sdk_row_field(node, jui_basic_slider_label, 2);
    CHECK_EQ_U64(test, sdk_text_length(node, blue), 4);
    CHECK_EQ_U64(test, sdk_text_byte(node, blue, 0), 'B');
    CHECK_EQ_U64(test, sdk_text_length(node, missing), 0);
    CHECK_EQ_U64(test, sdk_text_hash(node, blue), sdk_text_hash(node, sdk_option(jui_basic_slider_label, 1, sdk_option_label)));
}

static void packages_build_text_to_draw_and_write(ctest_t *test) {
    slider_screen();
    uint32_t node = kit_node_of(&engine, slot_slider);
    put_text("half");
    CHECK(test, sdk_text_size(node, sdk_ref_scratch, sdk_style_body, 0) != 0);
    sdk_write_text(node, jui_basic_slider_value, sdk_ref_scratch);
    CHECK(test, level_is("half"));
    uint32_t refused = engine.frame.refused;
    for (uint32_t i = 0; i < too_many; i++) {
        uint32_t used = sdk_scratch_put('x');
        (void)used;
    }
    CHECK_EQ_U64(test, engine.frame.reads.scratch_used, jui_scratch_bytes);
    CHECK(test, engine.frame.refused > refused);
    CHECK_EQ_U64(test, sdk_scratch_put(UINT8_MAX + 1), 0);
}

static void packages_write_a_row_field(ctest_t *test) {
    slider_screen();
    uint32_t node = kit_node_of(&engine, slot_slider);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    kit_text(&engine, slot_hidden, "text", "label");
    jui_frame_enter(&engine);
    sdk_row_key(text, jui_basic_text_text);
    put_text("Green");
    sdk_write_text(node, sdk_row_field(node, jui_basic_slider_label, 1), sdk_ref_scratch);
    CHECK(test, text_at("/options/1/label", "Green"));
    CHECK(test, text_at("/options/0/label", "Red"));
}

static void local_texts_belong_to_their_node(ctest_t *test) {
    slider_screen();
    uint32_t slider = kit_node_of(&engine, slot_slider);
    uint32_t hidden = kit_node_of(&engine, slot_hidden);
    uint32_t root = kit_node_of(&engine, slot_root);
    put_text("abc");
    sdk_write_text(slider, sdk_ref_local, sdk_ref_scratch);
    put_text("de");
    sdk_write_text(hidden, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, sdk_text_length(slider, sdk_ref_local), 3);
    CHECK_EQ_U64(test, sdk_text_byte(hidden, sdk_ref_local, 1), 'e');
    uint32_t refused = engine.frame.refused;
    sdk_write_text(root, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
    sdk_scratch_clear();
    sdk_write_text(slider, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, sdk_text_length(slider, sdk_ref_local), 0);
    put_text("xy");
    sdk_write_text(root, sdk_ref_local, sdk_ref_scratch);
    CHECK_EQ_U64(test, sdk_text_length(root, sdk_ref_local), 2);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
    CHECK_EQ_U64(test, sdk_text_length(hidden, sdk_ref_local), 2);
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
    slider_screen();
    uint32_t node = kit_node_of(&engine, slot_slider);
    engine.focus.row = engine.frame.row[node];
    engine.focus.item = engine.frame.item[node];
    CHECK_EQ_U64(test, sdk_composing(node), 0);
    engine.focus.compose_end = 1;
    CHECK_EQ_U64(test, sdk_composing(node), 1);
    CHECK_EQ_U64(test, sdk_composing(kit_node_of(&engine, slot_hidden)), 0);
}

static void package_rows_enter_the_a11y_table(ctest_t *test) {
    slider_screen();
    uint32_t node = kit_node_of(&engine, slot_hidden);
    uint32_t entry = sdk_a11y_row(node, 3, 0, sdk_role_row);
    sdk_a11y_row_box(entry, sdk_point(0, 40), sdk_size(200, 32));
    CHECK_EQ_U64(test, entry, engine.frame.a11y_rows.count - 1);
    sdk_a11y_row_text(entry, jui_basic_text_text);
    sdk_a11y_row_position(entry, sdk_axis_vertical, 4, 100000);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, 0, 3);
    sdk_a11y_row_state(entry, sdk_a11y_active);
    const JuiA11yRow *kept = &engine.frame.a11y_rows.rows[entry];
    CHECK_EQ_U64(test, kept->text_length, 4);
    CHECK_EQ_U64(test, kept->position[1], 100000);
    CHECK_EQ_U64(test, kept->position[3], 3);
    sdk_a11y_row_level(entry, 2);
    CHECK_EQ_U64(test, kept->position[4], 2);
    CHECK_EQ_U64(test, kept->point, sdk_point(0, 40));
    CHECK_EQ_U64(test, kept->flags, sdk_a11y_active);
    uint32_t refused = engine.frame.refused;
    while (sdk_a11y_row(node, 4, 1, sdk_role_cell) != sdk_node_none) {
    }
    CHECK_EQ_U64(test, engine.frame.a11y_rows.count, jui_a11y_row_cap);
    CHECK_EQ_U64(test, engine.frame.refused, refused + 1);
    sdk_a11y_row_state(jui_a11y_row_cap, sdk_a11y_selected);
}

static void fill_distinct_text(char *out, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        out[i] = (char)('!' + i);
    }
    out[length] = 0;
}

static uint32_t read_span_evals(uint32_t node, SdkTextSpan span, uint32_t *length_out) {
    uint32_t before = engine.frame.text_evals;
    *length_out = sdk_text_copy(node, jui_basic_text_text, &span);
    return engine.frame.text_evals - before;
}

static void check_partial_offset_read(ctest_t *test, uint32_t text, const char *sample) {
    uint8_t chunk[16];
    uint32_t length = 0;
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){chunk, sizeof chunk, 13}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
    CHECK_EQ_U64(test, memcmp(chunk, sample + 13, sizeof chunk), 0);
    memset(chunk, 0x5a, sizeof chunk);
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){chunk, sizeof chunk, 55}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
    CHECK_EQ_U64(test, memcmp(chunk, sample + 55, 9), 0);
    for (uint32_t i = 9; i < sizeof chunk; i++) {
        CHECK_EQ_U64(test, chunk[i], 0x5a);
    }
}

static void text_copy_reads_distinct_bytes_at_offsets(ctest_t *test) {
    char sample[65];
    fill_distinct_text(sample, 64);
    slider_screen();
    kit_text(&engine, slot_hidden, "text", sample);
    jui_frame_enter(&engine);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    uint8_t full[64];
    uint32_t length = 0;
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){full, sizeof full, 0}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
    CHECK_EQ_U64(test, memcmp(full, sample, sizeof full), 0);
    check_partial_offset_read(test, text, sample);
    CHECK_EQ_U64(test, read_span_evals(text, (SdkTextSpan){0, 0, 0}, &length), 1);
    CHECK_EQ_U64(test, length, 64);
}

static void range_inside_accepts_inside_and_zero_length(ctest_t *test) {
    JuiRange window = {1000, 2000};
    CHECK(test, jui_frame_range_inside(window, 1000, 1000));
    CHECK(test, jui_frame_range_inside(window, 1200, 64));
    CHECK(test, jui_frame_range_inside(window, 1000, 0));
    CHECK(test, jui_frame_range_inside(window, 2000, 0));
}

static void range_inside_rejects_outside_and_overflow(ctest_t *test) {
    JuiRange window = {1000, 2000};
    CHECK(test, !jui_frame_range_inside(window, 1950, 51));
    CHECK(test, !jui_frame_range_inside(window, 999, 2));
    CHECK(test, !jui_frame_range_inside(window, UINTPTR_MAX - 8, 16));
    CHECK(test, !jui_frame_range_inside(window, 1500, UINTPTR_MAX));
    CHECK(test, !jui_frame_range_inside(window, 999, 0));
    CHECK(test, !jui_frame_range_inside(window, 2001, 0));
}

typedef struct {
    uint8_t before[16];
    SdkTextSpan span;
    uint8_t buffer[16];
    uint8_t after[16];
} WindowArena;

static void check_window_refusal(ctest_t *test, uint32_t text, WindowArena *arena, SdkTextSpan *span) {
    memset(arena->before, 0x5a, sizeof arena->before);
    memset(arena->buffer, 0x5a, sizeof arena->buffer);
    memset(arena->after, 0x5a, sizeof arena->after);
    CHECK_EQ_U64(test, sdk_text_copy(text, jui_basic_text_text, span), 0);
    for (uint32_t i = 0; i < sizeof arena->before; i++) {
        CHECK_EQ_U64(test, arena->before[i], 0x5a);
        CHECK_EQ_U64(test, arena->buffer[i], 0x5a);
        CHECK_EQ_U64(test, arena->after[i], 0x5a);
    }
}

static void check_all_window_refusals(ctest_t *test, uint32_t text, WindowArena *arena) {
    SdkTextSpan outside_span = {arena->buffer, sizeof arena->buffer, 0};
    arena->span = (SdkTextSpan){arena->buffer, sizeof arena->buffer + 1, 0};
    check_window_refusal(test, text, arena, &arena->span);
    arena->span = (SdkTextSpan){arena->buffer, UINT32_MAX, 0};
    check_window_refusal(test, text, arena, &arena->span);
    arena->span = (SdkTextSpan){arena->before, sizeof arena->before, 0};
    check_window_refusal(test, text, arena, &arena->span);
    check_window_refusal(test, text, arena, &outside_span);
}

static void text_copy_enforces_package_window(ctest_t *test) {
    static const char sample[] = "0123456789abcdef";
    static const SdkPackage package = {0};
    WindowArena arena;
    slider_screen();
    kit_text(&engine, slot_hidden, "text", sample);
    jui_frame_enter(&engine);
    engine.packages[0] = &package;
    engine.call_package = &package;
    jui_frame_package_window(&engine, &package, (uintptr_t)&arena.span, (uintptr_t)arena.after);
    uint32_t text = kit_node_of(&engine, slot_hidden);
    check_all_window_refusals(test, text, &arena);
    arena.span = (SdkTextSpan){arena.buffer, sizeof arena.buffer, 0};
    CHECK_EQ_U64(test, sdk_text_copy(text, jui_basic_text_text, &arena.span), 16);
    CHECK_EQ_U64(test, memcmp(arena.buffer, sample, sizeof arena.buffer), 0);
    arena.span = (SdkTextSpan){0, 0, 0};
    CHECK_EQ_U64(test, sdk_text_copy(text, jui_basic_text_text, &arena.span), 16);
    jui_frame_package_windows_clear();
}

CTEST_SUITE("sdk",
           { "text_copy_reads_distinct_bytes_at_offsets", text_copy_reads_distinct_bytes_at_offsets },
           { "range_inside_accepts_inside_and_zero_length", range_inside_accepts_inside_and_zero_length },
           { "range_inside_rejects_outside_and_overflow", range_inside_rejects_outside_and_overflow },
           { "text_copy_enforces_package_window", text_copy_enforces_package_window },
           { "composing_only_on_the_focused_editor", composing_only_on_the_focused_editor },
           { "a_node_found_by_its_id", a_node_found_by_its_id },
           { "package_rows_enter_the_a11y_table", package_rows_enter_the_a11y_table },
           { "packages_read_bytes_and_row_fields", packages_read_bytes_and_row_fields },
           { "packages_build_text_to_draw_and_write", packages_build_text_to_draw_and_write },
           { "packages_write_a_row_field", packages_write_a_row_field },
           { "local_texts_belong_to_their_node", local_texts_belong_to_their_node },
           { "hover_follows_the_pointer", hover_follows_the_pointer },
           { "checks_report_the_first_failure", checks_report_the_first_failure },
            { "warnings_and_hints_do_not_fail_a_check", warnings_and_hints_do_not_fail_a_check },
           { "options_read_as_text", options_read_as_text },
           { "bound_list_toggles", bound_list_toggles },
           { "item_state_overflow_is_refused", item_state_overflow_is_refused },
           { "anchors_are_their_own_word", anchors_are_their_own_word },
           { "scaled_numbers_round_trip", scaled_numbers_round_trip },
           { "focus_is_visible_after_keys_only", focus_is_visible_after_keys_only })
