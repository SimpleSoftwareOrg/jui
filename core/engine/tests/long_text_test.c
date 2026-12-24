#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_editor,
    slot_first,
    slot_second,
    editor_catalog = 1,
    editor_hash = 0x10e9,
    editor_slot = 0,
    editor_width = 200,
    line_height = 20,
    lines = 100,
    line_bytes = 40,
    most_bytes = 4096,
    huge_bytes = 7000,
    row_points = 50,
    fillers = 7,
    filler_bytes = 4000,
    key_c = 'c',
    key_a = 'a',
    key_z = 'z',
    key_backspace = records_key_named_base + 1,
    key_down = records_key_named_base + records_named_arrow_down,
    limit = 5
};

static JuiEngine engine;
static uint32_t flags_now;
static uint32_t style_now;
static char typed[huge_bytes + 1];
static char expected[huge_bytes + 1];

static SdkSize editor_measure(SdkNode node, SdkSize max) {
    return node != sdk_node_none && max > 0 ? sdk_size(editor_width, lines * line_height) : 0;
}

static void editor_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_text_draw(node, editor_slot, point, style_now);
    sdk_text_editor(node, editor_slot, flags_now);
    sdk_focus(node, point, size);
}

static uint32_t editor_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return kind == sdk_event_text && sdk_text_edit(node, 0, sdk_edit_insert, argument) != sdk_node_none ? 1 : 0;
}

static const SdkComponent components[] = {{0, editor_measure, editor_paint, editor_event, 0}};
static const SdkPackage package = {.abi_hash = sdk_abi_hash, .catalog_hash = editor_hash, .component_count = 1, .components = components};

static void screen(uint32_t style, uint32_t flags, const char *text) {
    static const uint32_t root[] = {slot_editor};
    style_now = style;
    flags_now = flags;
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_catalog(&engine, editor_catalog, "https://example.org/long.json", editor_hash);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_editor, editor_catalog, 0);
    kit_slot_bound(&engine, slot_editor, 0, "/text");
    kit_data_text(&engine, "/text", text);
    uint32_t registered = jui_engine_register(&engine, &package);
    (void)registered;
    jui_engine_frame(&engine);
    kit_click(&engine, 2, 2);
    jui_engine_frame(&engine);
}

static JuiBytes value(void) {
    JuiBytes path = {(const uint8_t *)"/text", 5};
    return jui_data_text(&engine.data, jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path));
}

static bool value_is(const char *text) {
    return kit_text_is(value(), text) != 0;
}

static uint32_t loss(void) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    return sdk_text_edit(kit_node_of(&engine, slot_editor), 0, sdk_edit_loss, 0);
}

static char *filled(char *text, char letter, uint32_t count) {
    memset(text, letter, count);
    text[count] = 0;
    return text;
}

static char *page(char *text) {
    filled(text, 'a', lines * line_bytes);
    for (uint32_t i = 1; i < lines; i++) {
        text[i * line_bytes - 1] = '\n';
    }
    return text;
}

static void caret_to(uint32_t caret, uint32_t anchor) {
    engine.focus.caret = caret;
    engine.focus.anchor = anchor;
}

static void a_text_of_a_hundred_lines_is_edited_like_a_short_one(ctest_t *test) {
    screen(sdk_style_body, 0, page(expected));
    caret_to(50 * line_bytes, 50 * line_bytes);
    kit_type(&engine, "X");
    CHECK_EQ_U64(test, value().length, lines * line_bytes + 1);
    CHECK_EQ_U64(test, value().bytes[50 * line_bytes], 'X');
    kit_key(&engine, key_z, records_modifier_control);
    CHECK(test, value_is(page(expected)));
    caret_to(10 * line_bytes, 90 * line_bytes);
    kit_key(&engine, key_backspace, 0);
    CHECK_EQ_U64(test, value().length, 20 * line_bytes);
    kit_key(&engine, key_z, records_modifier_control);
    CHECK(test, value_is(expected));
    kit_key(&engine, key_z, records_modifier_control | records_modifier_shift);
    CHECK_EQ_U64(test, value().length, 20 * line_bytes);
    CHECK_EQ_U64(test, loss(), sdk_loss_none);
}

static void the_whole_text_is_copied_and_the_caret_goes_by_line(ctest_t *test) {
    screen(sdk_style_body, 0, page(expected));
    kit_key(&engine, key_a, records_modifier_control);
    kit_key(&engine, key_c, records_modifier_control);
    CHECK(test, kit_text_is((JuiBytes){engine.clip, engine.clip_length}, expected));
    caret_to(50 * line_bytes, 50 * line_bytes);
    jui_engine_frame(&engine);
    kit_key(&engine, key_down, 0);
    CHECK_EQ_U64(test, engine.focus.caret, 50 * line_bytes + row_points);
}

static void a_paste_that_is_too_long_keeps_what_fits_and_says_so(ctest_t *test) {
    screen(sdk_style_body, 0, "ab");
    caret_to(1, 1);
    kit_type(&engine, filled(typed, 'k', huge_bytes));
    CHECK_EQ_U64(test, value().length, most_bytes);
    CHECK_EQ_U64(test, value().bytes[most_bytes - 1], 'b');
    CHECK_EQ_U64(test, engine.focus.caret, most_bytes - 1);
    CHECK_EQ_U64(test, loss(), sdk_loss_cut);
    kit_type(&engine, "x");
    CHECK_EQ_U64(test, value().length, most_bytes);
    CHECK_EQ_U64(test, loss(), sdk_loss_cut);
    kit_key(&engine, key_backspace, 0);
    CHECK_EQ_U64(test, loss(), sdk_loss_none);
    kit_type(&engine, "x");
    CHECK_EQ_U64(test, loss(), sdk_loss_none);
    kit_key(&engine, key_z, records_modifier_control);
    CHECK_EQ_U64(test, value().length, most_bytes - 1);
}

static void a_paste_that_was_cut_is_taken_back_in_one_step(ctest_t *test) {
    screen(sdk_style_body, 0, "ab");
    caret_to(1, 1);
    kit_type(&engine, filled(typed, 'k', huge_bytes));
    kit_key(&engine, key_z, records_modifier_control);
    CHECK(test, value_is("ab"));
    CHECK_EQ_U64(test, loss(), sdk_loss_none);
}

static void ends_whole(ctest_t *test, const char *letter, uint32_t before) {
    uint32_t bytes = (uint32_t)strlen(letter);
    screen(sdk_style_body, 0, filled(expected, 'a', before));
    caret_to(before, before);
    typed[0] = 0;
    for (uint32_t i = 0; i < huge_bytes / bytes; i++) {
        memcpy(typed + i * bytes, letter, bytes + 1);
    }
    kit_type(&engine, typed);
    CHECK_EQ_U64(test, value().length, before + (most_bytes - before) / bytes * bytes);
    CHECK_EQ_U64(test, loss(), sdk_loss_cut);
}

static void a_paste_is_cut_between_whole_letters(ctest_t *test) {
    for (uint32_t before = 1; before <= 4; before++) {
        ends_whole(test, "\xf0\x9f\x98\x80", before);
        ends_whole(test, "e\xcc\x81", before);
        ends_whole(test, "\xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb", before);
    }
}

static void the_limit_of_the_page_stays_silent(ctest_t *test) {
    screen(sdk_style_body, limit << sdk_editor_limit_shift, "ab");
    caret_to(2, 2);
    kit_type(&engine, filled(typed, 'k', huge_bytes));
    CHECK(test, value_is("abkkk"));
    CHECK_EQ_U64(test, loss(), sdk_loss_none);
    screen(sdk_style_body, sdk_editor_read_only, "ab");
    kit_type(&engine, typed);
    CHECK(test, value_is("ab"));
    CHECK_EQ_U64(test, loss(), sdk_loss_none);
}

static void a_value_longer_than_the_editor_is_kept_and_closed(ctest_t *test) {
    screen(sdk_style_body, 0, filled(expected, 'a', most_bytes + 1));
    CHECK_EQ_U64(test, loss(), sdk_loss_closed);
    kit_type(&engine, "x");
    kit_key(&engine, key_backspace, 0);
    CHECK(test, value_is(expected));
    kit_data_text(&engine, "/text", "short");
    CHECK_EQ_U64(test, loss(), sdk_loss_none);
}

static void a_line_break_never_gets_into_a_field_of_one_line(ctest_t *test) {
    screen(sdk_style_body | sdk_text_one_line, 0, "abcd");
    caret_to(2, 2);
    kit_type(&engine, "X\r\nY");
    CHECK(test, value_is("abXYcd"));
    screen(sdk_style_body, 0, "abcd");
    caret_to(2, 2);
    kit_type(&engine, "X\nY");
    CHECK(test, value_is("abX\nYcd"));
}

static bool pasted_is(const char *first, const char *second, const char *kept) {
    static const uint32_t root[] = {slot_first, slot_second};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 2);
    kit_component(&engine, slot_first, "first", "TextField");
    kit_text(&engine, slot_first, "variant", first);
    kit_bound(&engine, slot_first, "value", "/other");
    kit_component(&engine, slot_second, "second", "TextField");
    kit_text(&engine, slot_second, "variant", second);
    kit_bound(&engine, slot_second, "value", "/text");
    kit_data_text(&engine, "/other", "abc");
    kit_data_text(&engine, "/text", "");
    jui_engine_frame(&engine);
    for (uint32_t i = 0; i < 2; i++) {
        kit_key(&engine, records_key_named_base + records_named_tab, 0);
        jui_engine_frame(&engine);
    }
    kit_type(&engine, "x\ny");
    return value_is(kept);
}

static void an_empty_field_takes_line_breaks_by_its_own_kind(ctest_t *test) {
    CHECK(test, pasted_is("shortText", "longText", "x\ny"));
    CHECK(test, pasted_is("longText", "shortText", "xy"));
    CHECK(test, pasted_is("longText", "longText", "x\ny"));
    CHECK(test, pasted_is("shortText", "shortText", "xy"));
}

static void a_full_data_model_is_said_too(ctest_t *test) {
    static const char *const paths[fillers] = {"/a", "/b", "/c", "/d", "/e", "/f", "/g"};
    screen(sdk_style_body, 0, "ab");
    for (uint32_t i = 0; i < fillers; i++) {
        kit_data_text(&engine, paths[i], filled(expected, 'a', filler_bytes));
    }
    kit_type(&engine, filled(typed, 'k', filler_bytes));
    CHECK(test, value().length < filler_bytes);
    CHECK_EQ_U64(test, engine.focus.caret < value().length + 1, true);
    CHECK_EQ_U64(test, loss(), sdk_loss_cut);
}

CTEST_SUITE("long_text",
            { "a_text_of_a_hundred_lines_is_edited_like_a_short_one", a_text_of_a_hundred_lines_is_edited_like_a_short_one },
            { "the_whole_text_is_copied_and_the_caret_goes_by_line", the_whole_text_is_copied_and_the_caret_goes_by_line },
            { "a_paste_that_is_too_long_keeps_what_fits_and_says_so", a_paste_that_is_too_long_keeps_what_fits_and_says_so },
            { "a_paste_that_was_cut_is_taken_back_in_one_step", a_paste_that_was_cut_is_taken_back_in_one_step },
            { "a_paste_is_cut_between_whole_letters", a_paste_is_cut_between_whole_letters },
            { "the_limit_of_the_page_stays_silent", the_limit_of_the_page_stays_silent },
            { "a_value_longer_than_the_editor_is_kept_and_closed", a_value_longer_than_the_editor_is_kept_and_closed },
            { "a_line_break_never_gets_into_a_field_of_one_line", a_line_break_never_gets_into_a_field_of_one_line },
            { "an_empty_field_takes_line_breaks_by_its_own_kind", an_empty_field_takes_line_breaks_by_its_own_kind },
            { "a_full_data_model_is_said_too", a_full_data_model_is_said_too })
