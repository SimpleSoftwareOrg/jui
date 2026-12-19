#include "context.h"

static const uint8_t range_name[] = "jui.visibleRange";
static const uint8_t key_name[] = "name";
static const uint8_t key_context[] = "context";
static const uint8_t key_path[] = "path";
static const uint8_t key_first[] = "first";
static const uint8_t key_count[] = "count";
static const uint8_t key_length[] = "length";

enum {
    range_members = 4,
    action_members = 2
};

static uint32_t report_of(JuiEngine *engine, uint32_t row) {
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        if (engine->windows[i].row == row) {
            return i;
        }
    }
    uint32_t slot = engine->window_next;
    engine->window_next = (slot + 1) % jui_window_cap;
    engine->windows[slot].row = row;
    engine->windows[slot].first = jui_row_none;
    engine->windows[slot].count = 0;
    return slot;
}

static void put_text(RecordsProgramWriter *writer, const uint8_t *text, uint32_t length) {
    records_program_text(writer, records_op_string, text, length);
}

static void put_number(RecordsProgramWriter *writer, const uint8_t *key, uint32_t length, uint32_t value) {
    put_text(writer, key, length);
    records_program_number(writer, value);
}

static uint32_t range_payload(JuiEngine *engine, const JuiWindowReport *seen, JuiBytes path, uint32_t length) {
    RecordsProgramWriter *writer = &engine->expr.writer;
    records_program_reset(writer);
    put_text(writer, key_name, sizeof key_name - 1);
    put_text(writer, range_name, sizeof range_name - 1);
    put_text(writer, key_context, sizeof key_context - 1);
    put_text(writer, key_path, sizeof key_path - 1);
    put_text(writer, path.bytes, path.length);
    put_number(writer, key_first, sizeof key_first - 1, seen->first);
    put_number(writer, key_count, sizeof key_count - 1, seen->count);
    put_number(writer, key_length, sizeof key_length - 1, length);
    records_program_emit(writer, records_op_object, range_members, 0);
    records_program_emit(writer, records_op_object, action_members, 0);
    return records_program_finish(writer, engine->payload, jui_payload_bytes);
}

bool jui_frame_window_send(JuiEngine *engine, const JuiWindowReport *seen, JuiBytes path, uint32_t length) {
    JuiWindowReport *last = &engine->windows[report_of(engine, seen->row)];
    if (last->first == seen->first && last->count == seen->count) {
        return true;
    }
    last->first = seen->first;
    last->count = seen->count;
    return jui_frame_send(engine, seen->row, range_payload(engine, seen, path, length));
}

static bool any_hole(const JuiData *data, uint32_t array, uint32_t first, uint32_t count) {
    bool hole = false;
    for (uint32_t i = first; i < first + count && !hole; i++) {
        uint32_t item = jui_data_item(data, array, i);
        hole = item == jui_data_none || jui_data_kind(data, item) == jui_kind_absent;
    }
    return hole;
}

void sdk_visible_range(SdkNode node, uint32_t slot, uint32_t first, uint32_t count) {
    JuiEngine *engine = context_engine();
    JuiBytes path = {0, 0};
    if (!context_slot_path(node, slot, &path)) {
        return;
    }
    uint32_t array = jui_data_find(&engine->data, engine->frame.context[node], path);
    uint32_t length = jui_data_declared(&engine->data, array);
    JuiWindowReport seen = {engine->frame.row[node], first, count};
    if (length > 0 && any_hole(&engine->data, array, first, count) && !jui_frame_window_send(engine, &seen, path, length)) {
        engine->frame.refused++;
    }
}

uint32_t sdk_modifiers(void) {
    const JuiEngine *engine = context_engine();
    uint32_t held = engine->input_modifiers & (sdk_modifier_shift | sdk_modifier_control | sdk_modifier_alt | sdk_modifier_meta);
    return held | ((held & engine->primary_modifier) != 0 ? sdk_modifier_primary : 0);
}

void sdk_escape_target(SdkNode node) {
    if (context_node(node)) {
        context_engine()->frame.escape_node = node;
    }
}
