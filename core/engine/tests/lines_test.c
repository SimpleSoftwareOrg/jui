#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

#include <string.h>

enum {
    slot_root,
    slot_note,
    slot_first,
    slot_text,
    slot_small,
    small_catalog = 1,
    small_hash = 0x4a11,
    key_tab = records_key_named_base + records_named_tab,
    key_up = records_key_named_base + records_named_arrow_up,
    key_down = records_key_named_base + records_named_arrow_down,
    first_line_end = 19,
    second_line_start = 20,
    text_end = 39,
    above_end = 19,
    compose_from = 10,
    compose_to = 30,
    stood_us = 2000000
};

static JuiEngine engine;

static void note_screen(const char *variant) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    uint32_t children[] = {slot_note};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_note, "note", "TextField");
    kit_bound(&engine, slot_note, "value", "/note");
    kit_text(&engine, slot_note, "variant", variant);
    kit_data_text(&engine, "/note", "");
    jui_engine_frame(&engine);
    kit_click(&engine, 20, 16);
    kit_type(&engine, "aaaa bbbb cccc dddd eeee ffff gggg hhhh");
    jui_engine_frame(&engine);
}

static uint32_t after_key(uint32_t key) {
    kit_key(&engine, key, 0);
    jui_engine_frame(&engine);
    return engine.focus.caret;
}

static void column_screen(uint32_t width, const char *text) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, 300);
    uint32_t children[] = {slot_note};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_note, "note", "TextField");
    kit_bound(&engine, slot_note, "value", "/note");
    kit_text(&engine, slot_note, "variant", "longText");
    kit_data_text(&engine, "/note", text);
    jui_engine_frame(&engine);
    kit_click(&engine, 20, 16);
    kit_key(&engine, records_key_named_base + records_named_home, records_modifier_control);
    jui_engine_frame(&engine);
}

static void right_times(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        kit_key(&engine, records_key_named_base + records_named_arrow_right, 0);
    }
    jui_engine_frame(&engine);
}

static uint32_t after_shift(uint32_t key) {
    kit_key(&engine, key, records_modifier_shift);
    jui_engine_frame(&engine);
    return engine.focus.caret;
}

static void up_and_down_move_a_line_in_long_text(ctest_t *test) {
    note_screen("longText");
    CHECK_EQ_U64(test, engine.focus.caret, text_end);
    CHECK_EQ_U64(test, after_key(key_up), above_end);
    CHECK_EQ_U64(test, after_key(key_down), text_end);
    CHECK_EQ_U64(test, after_key(key_up), above_end);
    CHECK_EQ_U64(test, after_key(key_up), 0);
    CHECK_EQ_U64(test, after_key(key_down), text_end);
    CHECK_EQ_U64(test, after_key(key_down), text_end);
}

static void points_and_hits_follow_the_wrap(ctest_t *test) {
    note_screen("longText");
    jui_frame_enter(&engine);
    uint32_t note = kit_node_of(&engine, slot_note);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, sdk_text_point(note, jui_basic_field_value, sdk_style_body, second_line_start), sdk_point(0, line));
    CHECK_EQ_U64(test, sdk_text_hit(note, jui_basic_field_value, sdk_style_body, sdk_point(1, line + 1)), second_line_start);
    CHECK_EQ_U64(test, sdk_text_hit(note, jui_basic_field_value, sdk_style_body, sdk_point(999, 1)), first_line_end);
    uint32_t one_line = sdk_style_body | sdk_text_one_line;
    CHECK_EQ_U64(test, sdk_top(sdk_text_point(note, jui_basic_field_value, one_line, second_line_start)), 0);
}

static void a_label_leaves_the_carets_lines_alone(ctest_t *test) {
    note_screen("longText");
    kit_text(&engine, slot_note, "label", "Note");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    uint32_t note = kit_node_of(&engine, slot_note);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    CHECK_EQ_U64(test, sdk_text_point(note, jui_basic_field_value, sdk_style_body, second_line_start), sdk_point(0, line));
    CHECK_EQ_U64(test, sdk_text_hit(note, jui_basic_field_value, sdk_style_body, sdk_point(999, 1)), first_line_end);
}

static void wrapped_text_keeps_the_right_padding(ctest_t *test) {
    note_screen("longText");
    uint32_t note = kit_node_of(&engine, slot_note);
    uint32_t right = sdk_left(engine.frame.point[note]) + sdk_width(engine.frame.size[note]);
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == note) {
            uint32_t inset = sdk_left(draw->point) - sdk_left(engine.frame.point[note]);
            CHECK(test, sdk_left(draw->point) + sdk_width(draw->size) + inset <= right);
            found++;
        }
    }
    CHECK(test, found > 0);
}

static void up_is_not_the_editors_on_one_line(ctest_t *test) {
    note_screen("shortText");
    CHECK_EQ_U64(test, after_key(key_up), text_end);
}

static uint32_t underline_runs(void) {
    uint32_t thickness = sdk_token(sdk_token_caret_width);
    uint32_t runs = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        bool flat = sdk_height(draw->size) == thickness && sdk_width(draw->size) > thickness;
        runs += draw->kind == jui_draw_rect && draw->style == sdk_box_caret && flat ? 1 : 0;
    }
    return runs;
}

static void compose_over(uint32_t start, uint32_t end) {
    JuiTextInput input = {records_text_compose_region, {0, 0}, start, end};
    (void)jui_frame_editor_text(&engine, &input);
}

static void a_composition_is_underlined_on_each_line(ctest_t *test) {
    note_screen("longText");
    compose_over(compose_from, compose_to);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, underline_runs(), 2);
    compose_over(compose_from, first_line_end);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, underline_runs(), 1);
}

static void two_fields_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    uint32_t children[] = {slot_first, slot_note};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_first, "first", "TextField");
    kit_bound(&engine, slot_first, "value", "/first");
    kit_component(&engine, slot_note, "note", "TextField");
    kit_bound(&engine, slot_note, "value", "/note");
    kit_data_text(&engine, "/first", "");
    kit_data_text(&engine, "/note", "aaaa bbbb cccc dddd eeee ffff gggg hhhh");
    jui_engine_frame(&engine);
    kit_click(&engine, 20, 16);
    jui_engine_frame(&engine);
}

static const JuiDraw *caret_bar(uint32_t node) {
    uint32_t thickness = sdk_token(sdk_token_caret_width);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_rect && draw->style == sdk_box_caret && draw->node == node && sdk_height(draw->size) > thickness) {
            return draw;
        }
    }
    return 0;
}

static void a_tab_into_a_long_one_line_field_keeps_its_caret_inside(ctest_t *test) {
    two_fields_screen();
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    uint32_t note = kit_node_of(&engine, slot_note);
    CHECK_EQ_U64(test, engine.focus.caret, text_end);
    const JuiDraw *caret = caret_bar(note);
    CHECK(test, caret != 0);
    uint32_t right = sdk_left(engine.frame.point[note]) + sdk_width(engine.frame.size[note]);
    CHECK(test, caret == 0 || sdk_left(caret->point) + sdk_width(caret->size) <= right);
}

static SdkSize place;

static SdkSize small_measure(SdkNode node, SdkSize max) {
    return sdk_child_count(node) > 0 && max > 0 ? place : 0;
}

static void small_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_place(sdk_child(node, 0), point, size > 0 ? place : 0);
}

static const SdkComponent small_components[] = {{0, small_measure, small_paint, 0, 0}};
static const SdkPackage small = {.abi_hash = sdk_abi_hash, .catalog_hash = small_hash, .component_count = 1, .components = small_components};

static void text_screen(uint32_t width, uint32_t height, const char *content) {
    static const uint32_t root[] = {slot_small};
    static const uint32_t words[] = {slot_text};
    place = sdk_size(width, height);
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 200, 300);
    kit_catalog(&engine, small_catalog, "https://example.org/small.json", small_hash);
    (void)jui_engine_register(&engine, &small);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_typed(&engine, slot_small, small_catalog, 0);
    kit_children(&engine, slot_small, words, 1);
    kit_component(&engine, slot_text, "text", "Text");
    kit_text(&engine, slot_text, "text", content);
    jui_engine_frame(&engine);
}

static const JuiDraw *text_draw(void) {
    uint32_t node = kit_node_of(&engine, slot_text);
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && draw->node == node) {
            return draw;
        }
    }
    return 0;
}

static bool text_drawn_is(const char *expected) {
    const JuiDraw *draw = text_draw();
    return draw != 0 && kit_text_is(jui_engine_draw_text(&engine, draw), expected) != 0;
}

static void text_that_fits_is_unchanged(ctest_t *test) {
    text_screen(64, 40, "abc");
    CHECK(test, text_drawn_is("abc"));
}

static void text_one_glyph_too_long_gets_ellipsis(ctest_t *test) {
    text_screen(24, 40, "abcd");
    CHECK(test, text_drawn_is("ab\xE2\x80\xA6"));
    CHECK(test, sdk_width(text_draw()->size) <= 24);
}

static void text_narrower_than_ellipsis_draws_nothing(ctest_t *test) {
    text_screen(7, 40, "abcd");
    CHECK(test, text_draw() == 0);
}

static void limited_height_ends_last_line_with_ellipsis(ctest_t *test) {
    text_screen(48, 22, "one two three four");
    const JuiDraw *draw = text_draw();
    JuiBytes text = draw != 0 ? jui_engine_draw_text(&engine, draw) : (JuiBytes){0, 0};
    uint32_t height = draw != 0 ? sdk_height(draw->size) : 0;
    bool ending = text.length >= 3 && memcmp(text.bytes + text.length - 3, "\xE2\x80\xA6", 3) == 0;
    CHECK(test, draw != 0 && ending);
    CHECK_EQ_U64(test, height, 22);
}

static void preedit(const char *bytes) {
    uint32_t length = (uint32_t)strlen(bytes);
    JuiTextInput input = {records_text_preedit, {(const uint8_t *)bytes, length}, length, length};
    (void)jui_frame_editor_text(&engine, &input);
}

static bool note_is(const char *text) {
    JuiBytes path = {(const uint8_t *)"/note", 5};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), path);
    return found != jui_data_none && kit_text_is(jui_data_text(&engine.data, found), text) != 0;
}

static void a_composition_stays_when_the_focus_goes_on(ctest_t *test) {
    static const uint32_t both[] = {slot_note, slot_first};
    note_screen("shortText");
    kit_component(&engine, slot_first, "first", "TextField");
    kit_bound(&engine, slot_first, "value", "/first");
    kit_children(&engine, slot_root, both, 2);
    jui_engine_frame(&engine);
    preedit("ni");
    CHECK(test, note_is("aaaa bbbb cccc dddd eeee ffff gggg hhhhni"));
    SdkPoint next = engine.frame.point[kit_node_of(&engine, slot_first)];
    kit_pointer_at(&engine, records_pointer_down, (KitPlace){sdk_left(next) + 20, sdk_top(next) + 16, engine.clock + stood_us});
    CHECK_EQ_U64(test, engine.focus.row, slot_first);
    jui_engine_frame(&engine);
    preedit("");
    CHECK(test, note_is("aaaa bbbb cccc dddd eeee ffff gggg hhhhni"));
}

static void up_and_down_keep_the_column_across_a_shorter_line(ctest_t *test) {
    column_screen(120, "abcdefghij ab abcdefghij");
    right_times(8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    CHECK_EQ_U64(test, after_key(key_down), 22);
    CHECK_EQ_U64(test, after_key(key_up), 13);
    CHECK_EQ_U64(test, after_key(key_up), 8);
    CHECK_EQ_U64(test, after_shift(key_down), 13);
    CHECK_EQ_U64(test, after_shift(key_down), 22);
    CHECK_EQ_U64(test, engine.focus.anchor, 8);
    CHECK_EQ_U64(test, after_shift(key_up), 13);
    CHECK_EQ_U64(test, after_shift(key_up), 8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    CHECK_EQ_U64(test, after_key(key_down), 22);
    kit_type(&engine, "V");
    CHECK(test, note_is("abcdefghij ab abcdefghVij"));
}

static void other_moves_reset_the_kept_column(ctest_t *test) {
    column_screen(120, "abcdefghij ab abcdefghij");
    right_times(8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    CHECK_EQ_U64(test, after_key(records_key_named_base + records_named_arrow_left), 12);
    CHECK_EQ_U64(test, after_key(key_down), 15);
    kit_type(&engine, "V");
    CHECK(test, note_is("abcdefghij ab aVbcdefghij"));
    column_screen(120, "abcdefghij ab abcdefghij");
    right_times(8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    kit_type(&engine, "x");
    CHECK_EQ_U64(test, after_key(key_down), 18);
    kit_type(&engine, "V");
    CHECK(test, note_is("abcdefghij abx abcVdefghij"));
    column_screen(120, "abcdefghij ab abcdefghij");
    right_times(8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    CHECK_EQ_U64(test, after_key(key_down), 22);
    CHECK_EQ_U64(test, after_key(key_down), 24);
    CHECK_EQ_U64(test, after_key(key_up), 13);
    CHECK_EQ_U64(test, after_key(key_up), 8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    SdkPoint origin = engine.frame.editor_point;
    kit_click_at(&engine, (KitPlace){sdk_left(origin) + 8, sdk_top(origin) + 4, stood_us});
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.caret, 1);
    CHECK_EQ_U64(test, after_key(key_down), 12);
    CHECK_EQ_U64(test, after_key(key_down), 15);
}

static void undo_and_tab_reset_the_kept_column(ctest_t *test) {
    column_screen(120, "abcdefghij ab abcdefghij");
    right_times(8);
    kit_type(&engine, "X");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, after_key(key_down), 14);
    kit_key(&engine, 'z', records_modifier_control);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.caret, 8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    CHECK_EQ_U64(test, after_key(key_down), 22);
    two_fields_screen();
    kit_viewport(&engine, 120, 300);
    kit_text(&engine, slot_first, "variant", "longText");
    kit_text(&engine, slot_note, "variant", "longText");
    kit_data_text(&engine, "/first", "abcdefghij ab abcdefghij");
    kit_data_text(&engine, "/note", "abcdefghij ab abcdefghij");
    jui_engine_frame(&engine);
    kit_key(&engine, records_key_named_base + records_named_home, records_modifier_control);
    right_times(8);
    CHECK_EQ_U64(test, after_key(key_down), 13);
    CHECK_EQ_U64(test, after_key(key_tab), 24);
    CHECK_EQ_U64(test, after_key(key_up), 13);
    CHECK_EQ_U64(test, after_key(key_up), 10);
}

static void wrapped_paragraph_keeps_the_column(ctest_t *test) {
    column_screen(120, "abcdefghij ab abcdefghij");
    right_times(8);
    uint32_t start = engine.focus.caret;
    CHECK_EQ_U64(test, start, 8);
    uint32_t down_one = after_key(key_down);
    uint32_t down_two = after_key(key_down);
    CHECK(test, down_one > start && down_two > down_one);
    CHECK_EQ_U64(test, after_key(key_up), down_one);
    CHECK_EQ_U64(test, after_key(key_up), start);
}

CTEST_SUITE("lines",
            { "up_and_down_move_a_line_in_long_text", up_and_down_move_a_line_in_long_text },
            { "up_and_down_keep_the_column_across_a_shorter_line", up_and_down_keep_the_column_across_a_shorter_line },
            { "other_moves_reset_the_kept_column", other_moves_reset_the_kept_column },
            { "undo_and_tab_reset_the_kept_column", undo_and_tab_reset_the_kept_column },
            { "wrapped_paragraph_keeps_the_column", wrapped_paragraph_keeps_the_column },
            { "points_and_hits_follow_the_wrap", points_and_hits_follow_the_wrap },
            { "a_label_leaves_the_carets_lines_alone", a_label_leaves_the_carets_lines_alone },
            { "wrapped_text_keeps_the_right_padding", wrapped_text_keeps_the_right_padding },
            { "up_is_not_the_editors_on_one_line", up_is_not_the_editors_on_one_line },
            { "a_composition_is_underlined_on_each_line", a_composition_is_underlined_on_each_line },
            { "a_tab_into_a_long_one_line_field_keeps_its_caret_inside", a_tab_into_a_long_one_line_field_keeps_its_caret_inside },
            { "a_composition_stays_when_the_focus_goes_on", a_composition_stays_when_the_focus_goes_on },
            { "text_that_fits_is_unchanged", text_that_fits_is_unchanged },
            { "text_one_glyph_too_long_gets_ellipsis", text_one_glyph_too_long_gets_ellipsis },
            { "text_narrower_than_ellipsis_draws_nothing", text_narrower_than_ellipsis_draws_nothing },
            { "limited_height_ends_last_line_with_ellipsis", limited_height_ends_last_line_with_ellipsis })
