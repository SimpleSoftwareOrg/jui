#include "context.h"

#include <string.h>

enum {
    row_path_bytes = 256,
    row_digit_cap = 10,
    row_decimal_base = 10
};

static const uint8_t digit_glyphs[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};
static const uint8_t slash_byte[] = "/";
static uint8_t row_path[row_path_bytes];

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

static uint32_t put_bytes(uint8_t *out, uint32_t used, JuiBytes bytes) {
    if (used > row_path_bytes || bytes.length > row_path_bytes - used) {
        return row_path_bytes + 1;
    }
    memcpy(out + used, bytes.bytes, bytes.length);
    return used + bytes.length;
}

static uint32_t put_number(uint8_t *out, uint32_t used, uint32_t number) {
    uint8_t digits[row_digit_cap];
    uint32_t count = 0;
    do {
        digits[row_digit_cap - 1 - count] = digit_glyphs[number % row_decimal_base];
        number /= row_decimal_base;
        count++;
    } while (number > 0 && count < row_digit_cap);
    JuiBytes bytes = {digits + row_digit_cap - count, count};
    return put_bytes(out, used, bytes);
}

bool context_row_path(uint32_t reference, JuiBytes *path) {
    uint32_t index = reference >> sdk_option_index_shift;
    if (index == 0 || index > jui_row_field_cap) {
        return false;
    }
    const JuiRowField *field = &context_engine()->frame.reads.row_fields[index - 1];
    JuiBytes base = {0, 0};
    bool live = context_node(field->node) && context_node(field->key_node);
    JuiBytes key = live ? context_text(field->key_node, field->key_slot) : base;
    if (key.length == 0 || !context_slot_path(field->node, field->slot, &base)) {
        return false;
    }
    JuiBytes slash = {slash_byte, 1};
    uint32_t used = put_number(row_path, put_bytes(row_path, put_bytes(row_path, 0, base), slash), field->row);
    used = put_bytes(row_path, put_bytes(row_path, used, slash), key);
    *path = (JuiBytes){row_path, used};
    return used <= row_path_bytes;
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
