#include <stdio.h>
#include <string.h>

#include "core/engine/walk.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_list,
    slot_row,
    slot_index,
    slot_text,
    task_count = 3
};

static JuiEngine engine;
static char path[32];
static char text[32];

static void tasks_screen(uint32_t offset) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t top[] = {slot_list};
    uint32_t cells[] = {slot_index, slot_text};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, top, 1);
    kit_component(&engine, slot_list, "list", "List");
    kit_template(&engine, slot_list, slot_row, "/tasks");
    kit_component(&engine, slot_row, "row", "Row");
    kit_children(&engine, slot_row, cells, 2);
    kit_component(&engine, slot_index, "item_index", "Text");
    kit_index(&engine, slot_index, "text", offset);
    kit_component(&engine, slot_text, "item_text", "Text");
    kit_bound(&engine, slot_text, "text", "");
    const char *names[task_count] = {"Buy Milk", "Clean Kitchen", "Pay Bills"};
    for (uint32_t i = 0; i < task_count; i++) {
        snprintf(path, sizeof path, "/tasks/%u", i);
        kit_data_text(&engine, path, names[i]);
    }
    jui_engine_frame(&engine);
}

static uint32_t row_node(uint32_t slot, uint32_t item) {
    for (uint32_t node = 0; node < jui_walk_count(&engine); node++) {
        JuiWalkNode walked;
        if (jui_walk_node(&engine, node, &walked) && walked.component == slot && walked.item == item) {
            return node;
        }
    }
    return jui_row_none;
}

static const char *text_of(uint32_t slot, uint32_t item) {
    JuiWalkProperty property = {{(const uint8_t *)"text", 4}, 0};
    JuiValue value;
    text[0] = 0;
    uint32_t node = row_node(slot, item);
    if (node == jui_row_none || !jui_walk_value(&engine, node, &property, &value)) {
        return text;
    }
    if (value.type == jui_type_number) {
        snprintf(text, sizeof text, "%g", jui_number_to_double(value.number));
    } else if (value.type == jui_type_string && value.text.length < sizeof text) {
        memcpy(text, value.text.bytes, value.text.length);
        text[value.text.length] = 0;
    }
    return text;
}

static void each_item_has_its_own_index_and_text(ctest_t *test) {
    tasks_screen(0);
    CHECK_EQ_STR(test, text_of(slot_index, 0), "0");
    CHECK_EQ_STR(test, text_of(slot_index, 2), "2");
    CHECK_EQ_STR(test, text_of(slot_text, 0), "Buy Milk");
    CHECK_EQ_STR(test, text_of(slot_text, 1), "Clean Kitchen");
    CHECK_EQ_STR(test, text_of(slot_text, 2), "Pay Bills");
    CHECK_EQ_U64(test, row_node(slot_index, task_count), jui_row_none);
}

static void an_offset_counts_from_it(ctest_t *test) {
    tasks_screen(1);
    CHECK_EQ_STR(test, text_of(slot_index, 0), "1");
    CHECK_EQ_STR(test, text_of(slot_index, 2), "3");
}

CTEST_SUITE("rows",
           { "each_item_has_its_own_index_and_text", each_item_has_its_own_index_and_text },
           { "an_offset_counts_from_it", an_offset_counts_from_it })
