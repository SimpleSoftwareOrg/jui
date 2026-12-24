#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_editor,
    slot_second,
    editor_catalog = 1,
    editor_hash = 0x5eed,
    editor_width = 200,
    editor_height = 30,
    key_a = 'a',
    key_c = 'c',
    key_v = 'v',
    key_x = 'x',
    key_y = 'y',
    key_z = 'z',
    key_end = records_key_named_base + 10,
    many_words = 80,
    old_editor_list = 32,
    most_editors = 200,
    key_backspace = records_key_named_base + 1,
    caret_height = 20,
    limit = 3,
    seen_capacity = 16,
    replacement_point = 0xFFFD,
    latin_e_acute = 0xE9,
    cyrillic_ya = 0x042F,
    greek_omega = 0x03A9,
    emoji_grin = 0x1F600
};

static JuiEngine engine;
static uint32_t flags_now;
static uint32_t changes;
static uint32_t editor_slot;
static uint32_t seen_points[seen_capacity];
static uint32_t seen_count;

static SdkSize editor_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(editor_width, editor_height) : 0;
}

static void editor_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw(node, editor_slot, point, sdk_style_body);
    sdk_text_editor(node, editor_slot, flags_now);
    sdk_focus(node, point, size);
    if (sdk_focused(node) != 0) {
        sdk_rect(point, sdk_size(1, caret_height), sdk_box_caret);
    }
}

static uint32_t editor_event(SdkNode node, uint32_t kind, uint32_t argument) {
    changes += kind == sdk_event_change ? 1 : 0;
    if (kind == sdk_event_text && seen_count < seen_capacity) {
        seen_points[seen_count++] = argument;
    }
    bool typed = kind == sdk_event_text && sdk_text_edit(node, editor_slot, sdk_edit_insert, argument) != sdk_node_none;
    return typed || kind == sdk_event_press ? 1 : 0;
}

static const SdkComponent components[] = {{0, editor_measure, editor_paint, editor_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = editor_hash, .component_count = 1, .components = components};

static void screen_on(uint32_t slot, uint32_t flags, const char *text) {
    static const uint32_t root[] = {slot_editor};
    editor_slot = slot;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, editor_catalog, "https://example.org/editor.json", editor_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_editor, editor_catalog, 0);
    kit_slot_bound(&engine, slot_editor, 0, "/text");
    kit_data_text(&engine, "/text", text);
    flags_now = flags;
    uint32_t registered = jui_engine_register(&engine, &package);
    (void)registered;
    jui_engine_frame(&engine);
    kit_click(&engine, 2, 2);
    jui_engine_frame(&engine);
}

static void screen(uint32_t flags, const char *text) {
    screen_on(0, flags, text);
}

static bool path_is(const char *path_text, const char *text) {
    JuiBytes path = {(const uint8_t *)path_text, (uint32_t)strlen(path_text)};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    return found != jui_data_none && kit_text_is(jui_data_text(&engine.data, found), text) != 0;
}

static bool text_is(const char *text) {
    return path_is("/text", text);
}

static void read_only_fields_select_and_copy_but_never_change(ctest_t *test) {
    screen(sdk_editor_read_only, "abc");
    kit_type(&engine, "x");
    kit_key(&engine, key_backspace, 0);
    kit_key(&engine, key_a, records_modifier_control);
    kit_key(&engine, key_x, records_modifier_control);
    CHECK(test, text_is("abc"));
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), jui_request_copy);
    CHECK(test, kit_text_is((JuiBytes){engine.clip, engine.clip_length}, "abc"));
    CHECK(test, kit_text_is(jui_frame_selection(&engine), "abc"));
}

static void many_editors(uint32_t count, uint32_t flags) {
    static uint32_t list[most_editors];
    screen(flags, "abc");
    for (uint32_t i = 0; i < count; i++) {
        list[i] = slot_editor + i;
        kit_typed(&engine, list[i], editor_catalog, 0);
        kit_slot_bound(&engine, list[i], 0, "/text");
    }
    kit_viewport(&engine, 400, count * 2 * editor_height);
    kit_children(&engine, slot_root, list, count);
    jui_engine_frame(&engine);
    uint32_t top = sdk_top(engine.frame.point[kit_node_of(&engine, list[count - 1])]);
    kit_click(&engine, 2, top + 2);
}

static void every_editor_of_a_long_page_keeps_its_flags(ctest_t *test) {
    static const uint32_t counts[] = {old_editor_list, old_editor_list + 1, most_editors};
    for (uint32_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        many_editors(counts[i], sdk_editor_read_only);
        CHECK_EQ_U64(test, engine.focus.row, jui_component_row(&engine.tables, slot_editor + counts[i] - 1));
        CHECK_EQ_U64(test, engine.frame.refused, 0);
        kit_type(&engine, "x");
        CHECK(test, text_is("abc"));
        many_editors(counts[i], limit << sdk_editor_limit_shift);
        kit_type(&engine, "x");
        CHECK(test, text_is("abc"));
        many_editors(counts[i], 0);
        kit_type(&engine, "x");
        CHECK(test, !text_is("abc"));
    }
}

static void flags_that_change_after_the_press_hold_for_the_next_key(ctest_t *test) {
    screen(0, "abc");
    flags_now = sdk_editor_read_only;
    jui_engine_frame(&engine);
    kit_type(&engine, "x");
    CHECK(test, text_is("abc"));
    flags_now = 0;
    jui_engine_frame(&engine);
    kit_type(&engine, "x");
    CHECK(test, !text_is("abc"));
}

static void disabled_fields_neither_change_nor_select(ctest_t *test) {
    screen(sdk_editor_disabled, "abc");
    kit_type(&engine, "x");
    kit_key(&engine, key_a, records_modifier_control);
    CHECK(test, text_is("abc"));
    CHECK_EQ_U64(test, jui_frame_selection(&engine).length, 0);
}

static void the_limit_stops_typing_and_pasting(ctest_t *test) {
    screen(limit << sdk_editor_limit_shift, "");
    kit_type(&engine, "abcd");
    CHECK(test, text_is("abc"));
    kit_key(&engine, key_backspace, 0);
    CHECK(test, text_is("ab"));
    kit_key(&engine, key_v, records_modifier_control);
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), jui_request_paste);
}

static void masked_fields_hide_their_text_and_never_copy(ctest_t *test) {
    screen(sdk_editor_masked, "1234");
    kit_key(&engine, key_a, records_modifier_control);
    kit_key(&engine, key_c, records_modifier_control);
    CHECK_EQ_U64(test, jui_engine_take_requests(&engine), 0);
    JuiEditState state;
    CHECK(test, jui_frame_edit_state(&engine, &state));
    CHECK_EQ_U64(test, state.text.length, 0);
    CHECK_EQ_U64(test, state.selection_start, 0);
    CHECK_EQ_U64(test, state.selection_end, 4);
    CHECK_EQ_U64(test, state.flags & sdk_editor_masked, sdk_editor_masked);
}

static void the_edit_state_counts_bytes_and_carries_the_caret(ctest_t *test) {
    screen(0, "");
    kit_type(&engine, "аб");
    jui_engine_frame(&engine);
    JuiEditState state;
    CHECK(test, jui_frame_edit_state(&engine, &state));
    CHECK(test, kit_text_is(state.text, "аб"));
    CHECK_EQ_U64(test, state.selection_start, 4);
    CHECK_EQ_U64(test, state.selection_end, 4);
    CHECK_EQ_U64(test, sdk_height(state.caret.size), caret_height);
    kit_click(&engine, editor_width + 50, 200);
    CHECK(test, !jui_frame_edit_state(&engine, &state));
}

static void type_each(const char *text) {
    char one[2] = {0, 0};
    for (const char *cursor = text; *cursor != 0; cursor++) {
        one[0] = *cursor;
        kit_type(&engine, one);
    }
}

static void undo(void) {
    kit_key(&engine, key_z, records_modifier_control);
}

static void redo(void) {
    kit_key(&engine, key_z, records_modifier_control | records_modifier_shift);
}

static void typing_undoes_by_word_and_redoes_exactly(ctest_t *test) {
    screen(0, "");
    type_each("one two");
    undo();
    CHECK(test, text_is("one "));
    undo();
    CHECK(test, text_is(""));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), jui_history_can_redo);
    redo();
    CHECK(test, text_is("one "));
    kit_key(&engine, key_y, records_modifier_control);
    CHECK(test, text_is("one two"));
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), jui_history_can_undo);
}

static void erasing_and_pasting_undo_as_one_step(ctest_t *test) {
    screen(0, "abc");
    kit_key(&engine, key_end, 0);
    kit_key(&engine, key_backspace, 0);
    kit_key(&engine, key_backspace, 0);
    CHECK(test, text_is("a"));
    kit_type(&engine, "pasted text");
    undo();
    CHECK(test, text_is("a"));
    undo();
    CHECK(test, text_is("abc"));
    redo();
    redo();
    CHECK(test, text_is("apasted text"));
}

static void a_paste_after_typing_is_its_own_step(ctest_t *test) {
    screen(0, "");
    type_each("ab");
    kit_type(&engine, "cd");
    type_each("e");
    CHECK(test, text_is("abcde"));
    undo();
    CHECK(test, text_is("abcd"));
    undo();
    CHECK(test, text_is("ab"));
    undo();
    CHECK(test, text_is(""));
}

static void an_agent_update_clears_the_history(ctest_t *test) {
    screen(0, "");
    type_each("ab");
    kit_data_text(&engine, "/text", "agent");
    CHECK_EQ_U64(test, jui_frame_history_state(&engine, kit_surface), 0);
    undo();
    CHECK(test, text_is("agent"));
}

static void every_record_that_changes_the_text_sends_one_notice(ctest_t *test) {
    screen(0, "abc");
    changes = 0;
    kit_key(&engine, key_end, 0);
    CHECK_EQ_U64(test, changes, 0);
    kit_key(&engine, key_backspace, 0);
    CHECK(test, text_is("ab"));
    CHECK_EQ_U64(test, changes, 1);
    kit_type(&engine, "xy");
    CHECK(test, text_is("abxy"));
    CHECK_EQ_U64(test, changes, 2);
    undo();
    CHECK_EQ_U64(test, changes, 3);
    kit_data_text(&engine, "/text", "agent");
    kit_frame(&engine, 1);
    CHECK_EQ_U64(test, changes, 3);
    screen(sdk_editor_read_only, "abc");
    changes = 0;
    kit_key(&engine, key_backspace, 0);
    kit_type(&engine, "z");
    CHECK_EQ_U64(test, changes, 0);
}

static void a_full_history_forgets_the_oldest_changes(ctest_t *test) {
    screen(0, "");
    for (uint32_t word = 0; word < many_words; word++) {
        type_each("w ");
    }
    uint32_t undone = 0;
    while (jui_frame_undo(&engine, kit_surface)) {
        undone++;
    }
    CHECK(test, undone > 0 && undone <= jui_history_cap);
    CHECK(test, !text_is(""));
    while (jui_frame_redo(&engine, kit_surface)) {
        undone--;
    }
    CHECK_EQ_U64(test, undone, 0);
    JuiBytes path = {(const uint8_t *)"/text", 5};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    CHECK_EQ_U64(test, jui_data_text(&engine.data, found).length, 2 * many_words);
}

static void a_local_editor_keeps_its_text_off_the_model(ctest_t *test) {
    screen_on(sdk_ref_local, 0, "kept");
    changes = 0;
    kit_type(&engine, "abc");
    kit_key(&engine, key_backspace, 0);
    jui_frame_enter(&engine);
    uint32_t node = kit_node_of(&engine, slot_editor);
    CHECK_EQ_U64(test, sdk_text_length(node, sdk_ref_local), 2);
    CHECK_EQ_U64(test, sdk_text_byte(node, sdk_ref_local, 1), 'b');
    CHECK(test, text_is("kept"));
    CHECK(test, changes >= 2);
    kit_key(&engine, key_a, records_modifier_control);
    kit_key(&engine, key_backspace, 0);
    CHECK_EQ_U64(test, engine.local_texts.count, 0);
}

static void type_and_expect(ctest_t *test, const char *bytes, const uint32_t *expected, uint32_t count) {
    seen_count = 0;
    CHECK_EQ_U64(test, kit_type(&engine, bytes), jui_apply_ok);
    CHECK_EQ_U64(test, seen_count, count);
    for (uint32_t i = 0; i < count && i < seen_count; i++) {
        CHECK_EQ_U64(test, seen_points[i], expected[i]);
    }
}

static void malformed_utf8_reaches_input_text_as_replacement(ctest_t *test) {
    static const uint32_t flanked[] = {'A', replacement_point, 'B'};
    static const uint32_t truncated[] = {'A', replacement_point};
    static const uint32_t valid[] = {latin_e_acute, cyrillic_ya, greek_omega, emoji_grin};
    screen(0, "");
    type_and_expect(test, "A\xC0\xAF" "B", flanked, 3);
    type_and_expect(test, "A\xED\xA0\x80" "B", flanked, 3);
    type_and_expect(test, "A\xF4\x90\x80\x80" "B", flanked, 3);
    type_and_expect(test, "A\xE2\x82", truncated, 2);
    type_and_expect(test, "\xC3\xA9\xD0\xAF\xCE\xA9\xF0\x9F\x98\x80", valid, 4);
}

static void empty_fields(uint32_t count) {
    static const uint32_t fields[] = {slot_editor, slot_second};
    editor_slot = 0;
    flags_now = 0;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, editor_catalog, "https://example.org/editor.json", editor_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, fields, count);
    kit_typed(&engine, slot_editor, editor_catalog, 0);
    kit_slot_bound(&engine, slot_editor, 0, "/text");
    kit_typed(&engine, slot_second, editor_catalog, 0);
    kit_slot_bound(&engine, slot_second, 0, "/other");
    uint32_t registered = jui_engine_register(&engine, &package);
    (void)registered;
    kit_data_text(&engine, "/text", "");
    kit_data_text(&engine, "/other", "");
    jui_engine_frame(&engine);
}

static void compose(const char *bytes) {
    static _Alignas(records_align) uint8_t buffer[128];
    uint32_t length = (uint32_t)strlen(bytes);
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, 0);
    RecordsText *record = records_writer_start(&writer, records_kind_text, RECORDS_NONE);
    record->phase = records_text_preedit;
    record->cursor_start = length;
    record->cursor_end = length;
    record->text = records_writer_tail(&writer, (const uint8_t *)bytes, length);
    (void)records_writer_finish(&writer);
    kit_raw(&engine, buffer, writer.used);
}

static void composed_text_right_after_a_press_reaches_the_field(ctest_t *test) {
    empty_fields(1);
    kit_pointer(&engine, records_pointer_down, 2, 2);
    compose("578");
    CHECK(test, text_is("578"));
}

static void a_key_right_after_a_press_edits_the_pressed_field(ctest_t *test) {
    empty_fields(1);
    kit_data_text(&engine, "/text", "578");
    jui_engine_frame(&engine);
    kit_pointer(&engine, records_pointer_down, 2, 2);
    kit_key(&engine, records_key_named_base + records_named_delete, 0);
    CHECK(test, text_is("78"));
    kit_type(&engine, "9");
    CHECK(test, text_is("978"));
}

static void composed_text_after_a_press_goes_to_the_second_field(ctest_t *test) {
    empty_fields(2);
    kit_click(&engine, 2, 2);
    jui_engine_frame(&engine);
    SdkPoint second = engine.frame.point[kit_node_of(&engine, slot_second)];
    kit_pointer(&engine, records_pointer_down, sdk_left(second) + 2, sdk_top(second) + 2);
    compose("578");
    CHECK(test, path_is("/text", ""));
    CHECK(test, path_is("/other", "578"));
}

static void a_held_double_click_keeps_its_word(ctest_t *test) {
    screen(0, "alpha beta");
    uint64_t second = engine.clock + 2 * jui_click_us;
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){2, 2, second});
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){2, 2, second});
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){2, 2, second});
    CHECK(test, kit_text_is(jui_frame_selection(&engine), "alpha"));
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){2, 2, second + jui_scroll_bar_hold_us});
    CHECK(test, kit_text_is(jui_frame_selection(&engine), "alpha"));
    kit_pointer_at(&engine, records_pointer_up, (KitPlace){2, 2, second + jui_scroll_bar_hold_us});
    kit_type(&engine, "x");
    CHECK(test, text_is("x beta"));
}

typedef struct {
    const char *was;
    const char *now;
    uint32_t places[2];
    uint32_t wanted[2];
} Carried;

static const Carried carried[] = {
    {"two cups ", "three cups ", {9, 9}, {11, 11}}, {"Ann", "77Ann", {3, 3}, {5, 5}}, {"one", "", {2, 1}, {0, 0}}, {"one two", "one three", {6, 5}, {9, 5}},
    {"one two", "1 two", {7, 4}, {5, 2}},           {"аб", "вгаб", {2, 1}, {4, 3}},   {"ab", "a", {2, 2}, {1, 1}}, {"a", "ab", {1, 1}, {2, 2}},
    {"two", "tweo", {2, 2}, {3, 3}},                {"two", "tweo", {3, 2}, {4, 2}},  {"two", "tweo", {2, 0}, {3, 0}}, {"two", "tweo", {0, 2}, {0, 3}},
};

static void screen_at(const char *text, uint32_t caret, uint32_t anchor) {
    screen(0, text);
    engine.focus.caret = caret;
    engine.focus.anchor = anchor;
}

static void the_caret_goes_with_the_text_the_agent_writes(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof carried / sizeof carried[0]; i++) {
        screen_at(carried[i].was, carried[i].places[0], carried[i].places[1]);
        kit_data_text(&engine, "/text", carried[i].now);
        jui_engine_frame(&engine);
        CHECK(test, engine.focus.caret == carried[i].wanted[0] && engine.focus.anchor == carried[i].wanted[1]);
    }
}

static void a_letter_in_one_batch_with_new_text_lands_at_its_place(ctest_t *test) {
    screen_at("two cups", 8, 8);
    kit_data_text(&engine, "/text", "three cups");
    kit_type(&engine, "!");
    CHECK(test, text_is("three cups!"));
}

static void a_drag_goes_on_from_its_letter_in_new_text(ctest_t *test) {
    screen(0, "two cups");
    kit_pointer(&engine, records_pointer_down, 90, 2);
    engine.press = (JuiPress){.place = {engine.focus.row, engine.focus.item}, .active = true};
    engine.focus.anchor = 4;
    jui_engine_frame(&engine);
    kit_data_text(&engine, "/text", "three cups");
    kit_pointer(&engine, records_pointer_move, 60, 2);
    kit_pointer(&engine, records_pointer_move, 10, 2);
    CHECK_EQ_U64(test, engine.focus.anchor, 6);
    CHECK_EQ_U64(test, engine.focus.caret, 1);
}

CTEST_SUITE("edit",
            { "read_only_fields_select_and_copy_but_never_change", read_only_fields_select_and_copy_but_never_change },
            { "every_editor_of_a_long_page_keeps_its_flags", every_editor_of_a_long_page_keeps_its_flags },
            { "flags_that_change_after_the_press_hold_for_the_next_key", flags_that_change_after_the_press_hold_for_the_next_key },
            { "disabled_fields_neither_change_nor_select", disabled_fields_neither_change_nor_select },
            { "the_limit_stops_typing_and_pasting", the_limit_stops_typing_and_pasting },
            { "masked_fields_hide_their_text_and_never_copy", masked_fields_hide_their_text_and_never_copy },
            { "the_edit_state_counts_bytes_and_carries_the_caret", the_edit_state_counts_bytes_and_carries_the_caret },
            { "typing_undoes_by_word_and_redoes_exactly", typing_undoes_by_word_and_redoes_exactly },
            { "erasing_and_pasting_undo_as_one_step", erasing_and_pasting_undo_as_one_step },
            { "a_paste_after_typing_is_its_own_step", a_paste_after_typing_is_its_own_step },
            { "an_agent_update_clears_the_history", an_agent_update_clears_the_history },
            { "every_record_that_changes_the_text_sends_one_notice", every_record_that_changes_the_text_sends_one_notice },
            { "a_full_history_forgets_the_oldest_changes", a_full_history_forgets_the_oldest_changes },
            { "a_local_editor_keeps_its_text_off_the_model", a_local_editor_keeps_its_text_off_the_model },
            { "malformed_utf8_reaches_input_text_as_replacement", malformed_utf8_reaches_input_text_as_replacement },
            { "composed_text_right_after_a_press_reaches_the_field", composed_text_right_after_a_press_reaches_the_field },
            { "a_key_right_after_a_press_edits_the_pressed_field", a_key_right_after_a_press_edits_the_pressed_field },
            { "composed_text_after_a_press_goes_to_the_second_field", composed_text_after_a_press_goes_to_the_second_field },
            { "a_held_double_click_keeps_its_word", a_held_double_click_keeps_its_word },
            { "the_caret_goes_with_the_text_the_agent_writes", the_caret_goes_with_the_text_the_agent_writes },
            { "a_letter_in_one_batch_with_new_text_lands_at_its_place", a_letter_in_one_batch_with_new_text_lands_at_its_place },
            { "a_drag_goes_on_from_its_letter_in_new_text", a_drag_goes_on_from_its_letter_in_new_text })
