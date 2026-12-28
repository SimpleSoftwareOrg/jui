#include "row_keys_kit.h"

#include <stdio.h>

#include "core/components/basic/basic.h"

JuiEngine engine;
static uint8_t record_buf[128];

static void rows_of(uint32_t slot) {
    static const char key[] = "juiRows";
    RecordsWriter writer;
    records_writer_open(&writer, record_buf, sizeof record_buf, 1);
    RecordsProperty *record = records_writer_start(&writer, records_kind_property, 0);
    record->surface = kit_surface;
    record->component = slot;
    record->key = RECORDS_NONE;
    record->value = records_value_boolean;
    record->number = 1;
    record->key_name = records_writer_tail(&writer, key, sizeof key - 1);
    JuiBytes bytes = {record_buf, records_writer_finish(&writer) > 0 ? writer.used : 0};
    (void)jui_engine_apply(&engine, bytes);
}

void words(uint32_t slot, const char *name, const char *text) {
    kit_component(&engine, slot, name, "Text");
    kit_text(&engine, slot, "text", text);
}

static void button(uint32_t slot, const char *name) {
    kit_component(&engine, slot, name, "Button");
    kit_child_at(&engine, slot, "child", slot_word);
    kit_action(&engine, slot, name, "");
}

void begin(uint32_t height) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, height);
    words(slot_word, "word", "Row");
    button(slot_first, "first");
    button(slot_second, "second");
    button(slot_third, "third");
    button(slot_fourth, "fourth");
}

void group(uint32_t slot, const char *kind, const uint32_t *children, uint32_t count) {
    static const char *const names[] = {[slot_root] = "root", [slot_group] = "one", [slot_other_group] = "two",
                                        [slot_above] = "above", [slot_below] = "below"};
    kit_component(&engine, slot, names[slot], kind);
    rows_of(slot);
    kit_children(&engine, slot, children, count);
}

void column(uint32_t slot, const uint32_t *children, uint32_t count) {
    group(slot, "Column", children, count);
}

void press(uint32_t usage, uint32_t modifiers) {
    kit_key(&engine, usage, modifiers);
    jui_engine_frame(&engine);
}

bool on_node(uint32_t node) {
    return engine.focus.row == engine.frame.row[node] && engine.focus.item == engine.frame.item[node];
}

bool is_on(uint32_t slot) {
    return on_node(kit_node_of(&engine, slot));
}

void templated_rows(uint32_t list, uint32_t row, const char *items, uint32_t count) {
    static char path[32];
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "%s/%u", items, i);
        kit_data_text(&engine, path, "Row");
    }
    kit_component(&engine, row, items, "Button");
    kit_child_at(&engine, row, "child", slot_word);
    kit_component(&engine, list, items, "List");
    rows_of(list);
    kit_template(&engine, list, row, items);
}

void templated(uint32_t list, uint32_t row, const char *items) {
    templated_rows(list, row, items, item_count);
}

uint32_t holder_of_focus(void) {
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if ((engine.frame.rows[node] & jui_row_answers) != 0 && on_node(node)) {
            return engine.frame.parent[node];
        }
    }
    return jui_row_none;
}

void long_list(void) {
    static const uint32_t root[] = {slot_list};
    begin(view_height);
    templated(slot_list, slot_row, "/items");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

uint32_t focused_index(void) {
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        if ((engine.frame.rows[node] & jui_row_answers) != 0 && on_node(node)) {
            return engine.frame.index[node];
        }
    }
    return jui_row_none;
}
