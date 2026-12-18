#include "context.h"

#include <string.h>

enum {
    mantissa_bytes = sizeof(int64_t),
    flag_bytes = 1,
    number_bytes = 1 + sizeof(int64_t) + 1
};

static const uint8_t flag_true[] = {jui_value_true};
static const uint8_t flag_false[] = {jui_value_false};
static const uint8_t number_tag[] = {jui_value_number};
static const uint8_t zero_scale[] = {0};

bool context_slot_path(uint32_t node, uint32_t slot, JuiBytes *path) {
    if (!context_node(node)) {
        return false;
    }
    JuiBytes code = jui_component_slot(&context_engine()->tables, context_engine()->frame.row[node], slot);
    uint32_t offset = 0;
    if (!jui_expr_next_path(code, &offset, path) || offset != code.length) {
        return false;
    }
    return path->length > 0 && path->bytes[0] == '/' && path->length + 1 + context_word == code.length;
}

void context_write(uint32_t node, JuiBytes path, JuiBytes value) {
    JuiEngine *engine = context_engine();
    uint32_t surface = jui_component_surface(&engine->tables, engine->frame.row[node]);
    if (jui_data_set(&engine->data, surface, path, value) == jui_data_ok) {
        jui_tables_mark(&engine->tables, surface, path);
    }
}

void sdk_write_flag(SdkNode node, uint32_t slot, uint32_t value) {
    JuiBytes path = {0, 0};
    if (context_slot_path(node, slot, &path)) {
        JuiBytes encoded = {value != 0 ? flag_true : flag_false, flag_bytes};
        context_write(node, path, encoded);
    }
}

void sdk_write_number(SdkNode node, uint32_t slot, int32_t value) {
    JuiBytes path = {0, 0};
    if (!context_slot_path(node, slot, &path)) {
        return;
    }
    int64_t mantissa = value;
    uint8_t *encoded = context_engine()->encoded;
    memcpy(encoded, number_tag, 1);
    memcpy(encoded + 1, &mantissa, mantissa_bytes);
    memcpy(encoded + 1 + mantissa_bytes, zero_scale, 1);
    JuiBytes bytes = {encoded, number_bytes};
    context_write(node, path, bytes);
}
