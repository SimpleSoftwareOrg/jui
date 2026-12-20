#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_note,
    slot_first,
    key_tab = records_key_named_base + records_named_tab,
    key_up = records_key_named_base + records_named_arrow_up,
    key_down = records_key_named_base + records_named_arrow_down,
    first_line_end = 19,
    second_line_start = 20,
    text_end = 39,
    above_end = 19,
    compose_from = 10,
    compose_to = 30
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

static void up_and_down_move_a_line_in_long_text(ctest_t *test) {
    note_screen("longText");
    CHECK_EQ_U64(test, engine.focus.caret, text_end);
    CHECK_EQ_U64(test, after_key(key_up), above_end);
    CHECK_EQ_U64(test, after_key(key_down), text_end);
    CHECK_EQ_U64(test, after_key(key_up), above_end);
    CHECK_EQ_U64(test, after_key(key_up), 0);
    CHECK_EQ_U64(test, after_key(key_down), second_line_start);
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

static void a_composition_is_underlined_on_each_line(ctest_t *test) {
    note_screen("longText");
    engine.focus.compose_start = compose_from;
    engine.focus.compose_end = compose_to;
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, underline_runs(), 2);
    engine.focus.compose_end = first_line_end;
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

CTEST_SUITE("lines",
            { "up_and_down_move_a_line_in_long_text", up_and_down_move_a_line_in_long_text },
            { "points_and_hits_follow_the_wrap", points_and_hits_follow_the_wrap },
            { "wrapped_text_keeps_the_right_padding", wrapped_text_keeps_the_right_padding },
            { "up_is_not_the_editors_on_one_line", up_is_not_the_editors_on_one_line },
            { "a_composition_is_underlined_on_each_line", a_composition_is_underlined_on_each_line },
            { "a_tab_into_a_long_one_line_field_keeps_its_caret_inside", a_tab_into_a_long_one_line_field_keeps_its_caret_inside })
