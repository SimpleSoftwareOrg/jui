#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "kit.h"
#include "theme/theme.h"

enum {
    slot_root,
    slot_first,
    slot_part,
    slot_words,
    slot_last,
    slot_button,
    slot_list,
    slot_row,
    slot_cell,
    view_width = 300,
    view_height = 400,
    key_tab = records_key_named_base + records_named_tab,
    key_enter = records_key_named_base + records_named_enter
};

static JuiEngine engine;
static RecordsProgramWriter writer;
static uint8_t program[256];

static void add_text(uint32_t slot, const char *name, const char *words) {
    kit_component(&engine, slot, name, "Text");
    kit_text(&engine, slot, "text", words);
}

static void start(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_component(&engine, slot_root, "root", "Column");
}

static void a_page_with_a_part(void) {
    static const uint32_t top[] = {slot_first, slot_part, slot_last};
    static const uint32_t inside[] = {slot_words};
    start();
    kit_children(&engine, slot_root, top, 3);
    add_text(slot_first, "first", "One");
    kit_component(&engine, slot_part, "part", "Column");
    kit_children(&engine, slot_part, inside, 1);
    add_text(slot_words, "words", "Two");
    add_text(slot_last, "last", "Three");
}

static bool stands(uint32_t slot) {
    return kit_node_of(&engine, slot) != jui_row_none;
}

static uint32_t top_of(uint32_t slot) {
    return sdk_top(engine.frame.point[kit_node_of(&engine, slot)]);
}

static void a_part_follows_its_path(ctest_t *test) {
    a_page_with_a_part();
    jui_engine_frame(&engine);
    uint32_t with_it = top_of(slot_last);
    CHECK(test, stands(slot_words));
    kit_bound(&engine, slot_part, "juiShown", "/on");
    kit_data_flag(&engine, "/on", 0);
    jui_engine_frame(&engine);
    CHECK(test, !stands(slot_words) && stands(slot_last));
    uint32_t without = top_of(slot_last);
    CHECK(test, without < with_it);
    kit_data_flag(&engine, "/on", 1);
    jui_engine_frame(&engine);
    CHECK(test, stands(slot_words));
    CHECK_EQ_U64(test, top_of(slot_last), with_it);
    kit_data_delete(&engine, "/on");
    jui_engine_frame(&engine);
    CHECK(test, !stands(slot_words));
    CHECK_EQ_U64(test, top_of(slot_last), without);
}

static void a_hidden_part_leaves_no_gap(ctest_t *test) {
    static const uint32_t top[] = {slot_first, slot_last};
    a_page_with_a_part();
    kit_bound(&engine, slot_part, "juiShown", "/on");
    jui_engine_frame(&engine);
    uint32_t hidden = top_of(slot_last);
    kit_children(&engine, slot_root, top, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, top_of(slot_last), hidden);
}

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void shown_by_call(const char *function, bool two) {
    records_program_reset(&writer);
    text_op(records_op_string, two ? "a" : "value");
    text_op(records_op_path, "/left");
    if (two) {
        text_op(records_op_string, "b");
        records_program_number(&writer, 0);
    }
    records_program_emit(&writer, records_op_object, two ? 2 : 1, 0);
    text_op(records_op_call, function);
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    kit_program(&engine, slot_part, "juiShown", bytes);
}

static void a_part_follows_a_comparison(ctest_t *test) {
    a_page_with_a_part();
    shown_by_call("juiLess", true);
    kit_data_number(&engine, "/left", 12);
    jui_engine_frame(&engine);
    CHECK(test, !stands(slot_words));
    kit_data_number(&engine, "/left", -1);
    jui_engine_frame(&engine);
    CHECK(test, stands(slot_words));
    kit_data_delete(&engine, "/left");
    jui_engine_frame(&engine);
    CHECK(test, !stands(slot_words));
}

static void a_part_follows_what_is_required(ctest_t *test) {
    a_page_with_a_part();
    shown_by_call("required", false);
    jui_engine_frame(&engine);
    CHECK(test, !stands(slot_words));
    kit_data_number(&engine, "/left", 0);
    jui_engine_frame(&engine);
    CHECK(test, stands(slot_words));
}

static void a_part_with_the_focus_goes_away(ctest_t *test) {
    static const uint32_t inside[] = {slot_button};
    static const uint32_t label[] = {slot_words};
    a_page_with_a_part();
    kit_children(&engine, slot_part, inside, 1);
    kit_component(&engine, slot_button, "button", "Button");
    kit_children(&engine, slot_button, label, 1);
    kit_child_at(&engine, slot_button, "child", slot_words);
    kit_action(&engine, slot_button, "press", "/left");
    kit_bound(&engine, slot_part, "juiShown", "/on");
    kit_data_flag(&engine, "/on", 1);
    jui_engine_frame(&engine);
    kit_key(&engine, key_tab, 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.row, engine.frame.row[kit_node_of(&engine, slot_button)]);
    kit_data_flag(&engine, "/on", 0);
    jui_engine_frame(&engine);
    CHECK(test, !stands(slot_button));
    CHECK_EQ_U64(test, engine.focus.row, jui_row_none);
    kit_key(&engine, key_enter, 0);
    jui_engine_frame(&engine);
    kit_data_flag(&engine, "/on", 1);
    jui_engine_frame(&engine);
    CHECK(test, stands(slot_button));
}

static void a_hidden_part_is_not_read_out(ctest_t *test) {
    a_page_with_a_part();
    kit_accessibility(&engine, slot_part, "Second part", "/more");
    kit_data_text(&engine, "/more", "What it is about");
    jui_engine_frame(&engine);
    uint32_t with_it = engine.frame.a11y_count;
    CHECK_EQ_U64(test, engine.frame.description_count, 1);
    kit_bound(&engine, slot_part, "juiShown", "/on");
    kit_data_flag(&engine, "/on", 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_count, with_it - 2);
    CHECK_EQ_U64(test, engine.frame.description_count, 0);
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        CHECK(test, engine.frame.a11y[i].node != kit_node_of(&engine, slot_part));
    }
    kit_data_flag(&engine, "/on", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.a11y_count, with_it);
}

static uint32_t beside_a_part(double weight, bool hidden) {
    static const uint32_t top[] = {slot_part, slot_last};
    static const uint32_t inside[] = {slot_words};
    start();
    kit_component(&engine, slot_root, "root", "Row");
    kit_children(&engine, slot_root, top, 2);
    kit_component(&engine, slot_part, "part", "Column");
    kit_number(&engine, slot_part, "weight", weight);
    kit_children(&engine, slot_part, inside, 1);
    add_text(slot_words, "words", "Two");
    add_text(slot_last, "last", "Three");
    if (hidden) {
        kit_bound(&engine, slot_part, "juiShown", "/on");
    }
    jui_engine_frame(&engine);
    return sdk_left(engine.frame.point[kit_node_of(&engine, slot_last)]);
}

static void a_hidden_part_gives_its_share_back(ctest_t *test) {
    uint32_t alone = beside_a_part(0, true);
    CHECK(test, alone < beside_a_part(0, false));
    CHECK(test, beside_a_part(0, false) < beside_a_part(1, false));
    CHECK_EQ_U64(test, beside_a_part(1, true), alone);
}

static uint32_t cells(void) {
    uint32_t count = 0;
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        count += jui_component_slot_id(&engine.tables, engine.frame.row[node]) == slot_cell ? 1 : 0;
    }
    return count;
}

static void rows_of_a_list_choose_themselves(ctest_t *test) {
    static const uint32_t top[] = {slot_list, slot_last};
    static const uint32_t inside[] = {slot_cell};
    start();
    kit_children(&engine, slot_root, top, 2);
    kit_component(&engine, slot_list, "list", "Column");
    kit_template(&engine, slot_list, slot_row, "/rows");
    kit_component(&engine, slot_row, "row", "Column");
    kit_children(&engine, slot_row, inside, 1);
    kit_bound(&engine, slot_row, "juiShown", "open");
    add_text(slot_cell, "cell", "Row");
    add_text(slot_last, "last", "End");
    kit_data_flag(&engine, "/rows/0/open", 1);
    kit_data_flag(&engine, "/rows/1/open", 0);
    kit_data_flag(&engine, "/rows/2/open", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, cells(), 2);
    uint32_t two = top_of(slot_last);
    kit_data_flag(&engine, "/rows/1/open", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, cells(), 3);
    CHECK(test, top_of(slot_last) > two);
    kit_data_flag(&engine, "/rows/0/open", 0);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, top_of(slot_last), two);
}

static void a_path_from_the_top_works_inside_a_row(ctest_t *test) {
    static const uint32_t inside[] = {slot_cell};
    start();
    kit_component(&engine, slot_root, "root", "Column");
    kit_template(&engine, slot_root, slot_row, "/rows");
    kit_component(&engine, slot_row, "row", "Column");
    kit_children(&engine, slot_row, inside, 1);
    kit_bound(&engine, slot_row, "juiShown", "/page/open");
    add_text(slot_cell, "cell", "Row");
    kit_data_number(&engine, "/rows/0/cents", 1);
    kit_data_number(&engine, "/rows/1/cents", 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, cells(), 0);
    kit_data_flag(&engine, "/page/open", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, cells(), 2);
}

static void sum_of_rows(uint32_t slot) {
    records_program_reset(&writer);
    text_op(records_op_string, "values");
    text_op(records_op_path, "/rows");
    text_op(records_op_string, "field");
    text_op(records_op_string, "cents");
    records_program_emit(&writer, records_op_object, 2, 0);
    text_op(records_op_call, "juiSum");
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    kit_program(&engine, slot, "text", bytes);
}

static bool waits(uint32_t slot) {
    return jui_component_dirty(&engine.tables, jui_component_row(&engine.tables, slot));
}

static uint32_t waiting(void) {
    uint32_t count = 0;
    for (uint32_t slot = slot_root; slot <= slot_last; slot++) {
        count += waits(slot) ? 1 : 0;
    }
    return count;
}

static bool shows(uint32_t slot, const char *words) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        JuiBytes text = jui_frame_words(&engine.frame, draw);
        if (draw->node == kit_node_of(&engine, slot) && text.length > 0) {
            return text.length == strlen(words) && memcmp(text.bytes, words, text.length) == 0;
        }
    }
    return words[0] == 0;
}

static void only_what_reads_a_value_is_worked_out_again(ctest_t *test) {
    a_page_with_a_part();
    sum_of_rows(slot_first);
    kit_bound(&engine, slot_last, "text", "/other");
    kit_data_number(&engine, "/rows/0/cents", 31000);
    kit_data_number(&engine, "/rows/1/cents", 12050);
    kit_data_number(&engine, "/other", 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, waiting(), 0);
    kit_data_number(&engine, "/rows/1/cents", 50);
    CHECK_EQ_U64(test, waiting(), 1);
    CHECK(test, waits(slot_first));
    jui_engine_frame(&engine);
    CHECK(test, shows(slot_first, "31050"));
    kit_data_number(&engine, "/other", 2);
    CHECK_EQ_U64(test, waiting(), 1);
    CHECK(test, waits(slot_last));
    kit_data_delete(&engine, "/rows/1/cents");
    CHECK(test, waits(slot_first));
    jui_engine_frame(&engine);
    CHECK(test, shows(slot_first, ""));
}

CTEST_SUITE("shown_part", { "a_part_follows_its_path", a_part_follows_its_path },
            { "a_hidden_part_leaves_no_gap", a_hidden_part_leaves_no_gap },
            { "a_part_follows_a_comparison", a_part_follows_a_comparison },
            { "a_part_follows_what_is_required", a_part_follows_what_is_required },
            { "a_part_with_the_focus_goes_away", a_part_with_the_focus_goes_away },
            { "a_hidden_part_is_not_read_out", a_hidden_part_is_not_read_out },
            { "a_hidden_part_gives_its_share_back", a_hidden_part_gives_its_share_back },
            { "rows_of_a_list_choose_themselves", rows_of_a_list_choose_themselves },
            { "a_path_from_the_top_works_inside_a_row", a_path_from_the_top_works_inside_a_row },
            { "only_what_reads_a_value_is_worked_out_again", only_what_reads_a_value_is_worked_out_again })
