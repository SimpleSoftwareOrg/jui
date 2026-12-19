#include "context.h"

#include <string.h>

uint32_t sdk_text_byte(SdkNode node, uint32_t slot, uint32_t index) {
    JuiBytes text = context_node(node) ? context_text(node, slot) : (JuiBytes){0, 0};
    return index < text.length ? text.bytes[index] : sdk_byte_end;
}

void sdk_scratch_clear(void) {
    JuiEngine *engine = context_engine();
    if (engine != 0) {
        engine->frame.reads.scratch_used = 0;
    }
}

uint32_t sdk_scratch_put(uint32_t byte) {
    JuiEngine *engine = context_engine();
    if (engine == 0 || byte > UINT8_MAX) {
        return 0;
    }
    JuiFrame *frame = &engine->frame;
    if (frame->reads.scratch_used >= jui_scratch_bytes) {
        frame->refused++;
        return 0;
    }
    frame->reads.scratch[frame->reads.scratch_used] = byte & UINT8_MAX;
    frame->reads.scratch_used++;
    return frame->reads.scratch_used;
}

void sdk_row_key(SdkNode key_node, uint32_t key_slot) {
    JuiEngine *engine = context_engine();
    if (engine != 0) {
        engine->frame.reads.row_key_node = key_node;
        engine->frame.reads.row_key_slot = key_slot;
    }
}

uint32_t sdk_row_field(SdkNode node, uint32_t slot, uint32_t row) {
    JuiEngine *engine = context_engine();
    if (!context_node(node) || !context_node(engine->frame.reads.row_key_node)) {
        return sdk_ref_row;
    }
    JuiFrame *frame = &engine->frame;
    uint32_t index = frame->reads.row_field_next % jui_row_field_cap;
    JuiRowField field = {node, slot, row, frame->reads.row_key_node, frame->reads.row_key_slot};
    frame->reads.row_fields[index] = field;
    frame->reads.row_field_next = index + 1;
    return sdk_ref_row | (index + 1) << sdk_option_index_shift;
}

static JuiValue row_value(uint32_t reference) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    uint32_t index = reference >> sdk_option_index_shift;
    JuiEngine *engine = context_engine();
    if (index == 0 || index > jui_row_field_cap) {
        return value;
    }
    const JuiRowField *field = &engine->frame.reads.row_fields[index - 1];
    if (!context_node(field->node) || !context_node(field->key_node)) {
        return value;
    }
    JuiValue list = context_slot_value(field->node, field->slot);
    JuiValue item = jui_expr_item(&engine->expr, &engine->data, list, field->row);
    JuiBytes key = {0, 0};
    bool named = jui_expr_text(&engine->expr, context_slot_value(field->key_node, field->key_slot), &key) == jui_expr_ok;
    bool keyed = item.type == jui_type_object || item.type == jui_type_node;
    return named && keyed && key.length > 0 ? jui_expr_key(&engine->expr, &engine->data, item, key) : value;
}

JuiValue context_package_text(uint32_t reference) {
    if ((reference & sdk_option_slot_mask) == sdk_ref_row) {
        return row_value(reference);
    }
    JuiValue value;
    memset(&value, 0, sizeof value);
    JuiFrame *frame = &context_engine()->frame;
    value.type = jui_type_string;
    value.text.bytes = frame->reads.scratch;
    value.text.length = frame->reads.scratch_used;
    return value;
}
