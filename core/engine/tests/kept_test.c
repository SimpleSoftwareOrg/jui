#include <string.h>

#include "core/components/basic/basic.h"
#include "core/frame/names.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    slot_item,
    options = 20,
    numbers = 250,
    second_start = 1000,
    text_slot = jui_basic_text_text
};

static JuiEngine engine;
static RecordsProgramWriter writer;
static uint8_t program[16384];

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static void send_program(uint32_t slot) {
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    kit_program(&engine, slot, "text", bytes);
}

static void send_options(uint32_t slot, uint32_t code, const char *label) {
    records_program_reset(&writer);
    for (uint32_t i = 0; i < options; i++) {
        text_op(records_op_string, "label");
        text_op(code, label);
        records_program_emit(&writer, records_op_object, 1, 0);
    }
    records_program_emit(&writer, records_op_list, options, 0);
    send_program(slot);
}

static void send_numbers(uint32_t slot, uint32_t start) {
    records_program_reset(&writer);
    for (uint32_t i = 0; i < numbers; i++) {
        records_program_number(&writer, start + i);
    }
    records_program_emit(&writer, records_op_list, numbers, 0);
    send_program(slot);
}

static void show(void) {
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
}

static void start(void) {
    static const uint32_t children[] = {slot_first, slot_second};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_first, "first", "Text");
    kit_component(&engine, slot_second, "second", "Text");
}

static uint32_t label_length(uint32_t node, uint32_t index) {
    return sdk_text_length(node, sdk_option(text_slot, index, sdk_option_label));
}

static uint32_t length_of(uint32_t slot, uint32_t index) {
    return label_length(kit_node_of(&engine, slot), index);
}

static void two_lists_stay_side_by_side(ctest_t *test) {
    start();
    send_options(slot_first, records_op_string, "one");
    send_options(slot_second, records_op_string, "three");
    show();
    (void)jui_expr_forget(&engine.expr);
    for (uint32_t i = 0; i < options; i++) {
        CHECK_EQ_U64(test, length_of(slot_first, i), 3);
        CHECK_EQ_U64(test, length_of(slot_second, i), 5);
    }
    CHECK_EQ_U64(test, engine.expr.kept_used, 2);
    CHECK_EQ_U64(test, engine.expr.kept_members, 2 * (options * 2 + options));
}

static void a_refreshed_component_shows_its_new_list(ctest_t *test) {
    start();
    send_options(slot_first, records_op_string, "one");
    send_options(slot_second, records_op_string, "three");
    show();
    CHECK_EQ_U64(test, length_of(slot_first, 1), 3);
    send_options(slot_first, records_op_string, "fifteen");
    CHECK_EQ_U64(test, engine.expr.kept_used, 0);
    show();
    CHECK_EQ_U64(test, length_of(slot_first, 1), 7);
    CHECK_EQ_U64(test, length_of(slot_second, 1), 5);
}

static void a_list_with_a_binding_follows_the_data(ctest_t *test) {
    start();
    send_options(slot_first, records_op_path, "/name");
    kit_data_text(&engine, "/name", "one");
    show();
    CHECK_EQ_U64(test, length_of(slot_first, 1), 3);
    CHECK_EQ_U64(test, engine.expr.kept_used, 0);
    kit_data_text(&engine, "/name", "three");
    CHECK_EQ_U64(test, length_of(slot_first, 1), 5);
    show();
    CHECK_EQ_U64(test, length_of(slot_first, 1), 5);
}

static uint32_t second_item(uint32_t node) {
    uint32_t next = node + 1;
    while (next < engine.frame.nodes && engine.frame.row[next] != engine.frame.row[node]) {
        next++;
    }
    return next;
}

static void the_items_of_a_template_read_their_own(ctest_t *test) {
    start();
    kit_template(&engine, slot_root, slot_item, "/items");
    kit_component(&engine, slot_item, "item", "Text");
    kit_data_container(&engine, "/items", records_value_array);
    kit_data_text(&engine, "/items/0/name", "one");
    kit_data_text(&engine, "/items/1/name", "three");
    send_options(slot_item, records_op_path, "name");
    show();
    uint32_t node = kit_node_of(&engine, slot_item);
    CHECK_EQ_U64(test, label_length(node, 1), 3);
    CHECK_EQ_U64(test, label_length(second_item(node), 1), 5);
    CHECK_EQ_U64(test, label_length(node, 1), 3);
}

static void long_numbers_are_read_one_by_one(ctest_t *test) {
    start();
    send_numbers(slot_first, 0);
    send_numbers(slot_second, second_start);
    show();
    uint32_t first = kit_node_of(&engine, slot_first);
    uint32_t second = kit_node_of(&engine, slot_second);
    CHECK_EQ_U64(test, sdk_list_count(first, text_slot), numbers);
    (void)jui_expr_forget(&engine.expr);
    engine.expr.member_used = 0;
    for (uint32_t i = 0; i < numbers; i++) {
        CHECK_EQ_U64(test, sdk_list_value(first, text_slot, i), i);
        CHECK_EQ_U64(test, sdk_list_value(second, text_slot, i), second_start + i);
    }
    CHECK_EQ_U64(test, engine.expr.member_used, 0);
    CHECK_EQ_U64(test, sdk_list_value(first, text_slot, numbers), 0);
}

CTEST_SUITE("kept",
            { "two_lists_stay_side_by_side", two_lists_stay_side_by_side },
            { "a_refreshed_component_shows_its_new_list", a_refreshed_component_shows_its_new_list },
            { "a_list_with_a_binding_follows_the_data", a_list_with_a_binding_follows_the_data },
            { "the_items_of_a_template_read_their_own", the_items_of_a_template_read_their_own },
            { "long_numbers_are_read_one_by_one", long_numbers_are_read_one_by_one })
