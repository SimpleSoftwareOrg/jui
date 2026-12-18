#include "kit.h"

#include <string.h>

static KitBuffer record;
static KitBuffer pool[64];
static uint32_t pool_next;
static uint32_t sequence;

void kit_reset(KitBuffer *buffer) {
    buffer->length = 0;
}

void kit_raw(KitBuffer *buffer, const void *bytes, uint32_t length) {
    if (length > 0 && buffer->length + length <= kit_bytes) {
        memcpy(buffer->bytes + buffer->length, bytes, length);
        buffer->length += length;
    }
}

void kit_byte(KitBuffer *buffer, uint8_t value) {
    kit_raw(buffer, &value, 1);
}

void kit_word(KitBuffer *buffer, uint32_t value) {
    kit_raw(buffer, &value, 4);
}

void kit_span(KitBuffer *buffer, const void *bytes, uint32_t length) {
    kit_word(buffer, length);
    kit_raw(buffer, bytes, length);
}

void kit_text(KitBuffer *buffer, const char *text) {
    kit_span(buffer, text, (uint32_t)strlen(text));
}

JuiBytes kit_view(const KitBuffer *buffer) {
    JuiBytes bytes = {buffer->bytes, buffer->length};
    return bytes;
}

void kit_code_string(KitBuffer *code, const char *text) {
    kit_byte(code, jui_op_string);
    kit_text(code, text);
}

void kit_code_path(KitBuffer *code, const char *path) {
    kit_byte(code, jui_op_path);
    kit_text(code, path);
}

void kit_code_number(KitBuffer *code, int64_t mantissa, uint8_t scale) {
    kit_byte(code, jui_op_number);
    kit_raw(code, &mantissa, 8);
    kit_byte(code, scale);
}

void kit_code_call(KitBuffer *code, uint8_t function, uint8_t count) {
    kit_byte(code, jui_op_call);
    kit_byte(code, function);
    kit_byte(code, count);
}

void kit_value_string(KitBuffer *value, const char *text) {
    kit_byte(value, 's');
    kit_text(value, text);
}

void kit_value_number(KitBuffer *value, int64_t mantissa, uint8_t scale) {
    kit_byte(value, 'n');
    kit_raw(value, &mantissa, 8);
    kit_byte(value, scale);
}

void kit_value_flag(KitBuffer *value, int flag) {
    kit_byte(value, flag ? 't' : 'f');
}

void kit_value_open(KitBuffer *value, char tag, uint32_t count) {
    kit_byte(value, (uint8_t)tag);
    kit_word(value, count);
}

void kit_value_key(KitBuffer *value, const char *key) {
    kit_byte(value, 'k');
    kit_text(value, key);
}

void kit_children(KitBuffer *children, const char *const *identifiers, uint32_t count) {
    kit_byte(children, 'l');
    for (uint32_t i = 0; i < count; i++) {
        kit_text(children, identifiers[i]);
    }
}

void kit_template(KitBuffer *children, const char *identifier, const char *path) {
    kit_byte(children, 't');
    kit_text(children, identifier);
    kit_text(children, path);
}

void kit_action(KitBuffer *action, const char *name, uint32_t count) {
    kit_byte(action, 'e');
    kit_text(action, name);
    kit_word(action, count);
}

void kit_action_entry(KitBuffer *action, const char *key, const KitBuffer *code) {
    kit_text(action, key);
    kit_span(action, code->bytes, code->length);
}

static void begin(uint32_t kind) {
    kit_reset(&record);
    kit_word(&record, 0);
    kit_word(&record, kind);
    kit_word(&record, ++sequence);
    kit_word(&record, 0);
}

static JuiApplyStatus finish(JuiEngine *engine) {
    memcpy(record.bytes, &record.length, 4);
    return jui_engine_apply(engine, kit_view(&record));
}

JuiApplyStatus kit_create(JuiEngine *engine, const char *surface) {
    begin(jui_record_create_surface);
    kit_text(&record, surface);
    kit_text(&record, "");
    return finish(engine);
}

JuiApplyStatus kit_put(JuiEngine *engine, const char *surface, const KitComponent *component) {
    begin(jui_record_update_component);
    kit_text(&record, surface);
    kit_text(&record, component->identifier);
    kit_word(&record, 0);
    kit_word(&record, component->kind);
    for (uint32_t slot = 0; slot < sdk_slot_count; slot++) {
        const KitBuffer *code = component->slots[slot];
        kit_span(&record, code != 0 ? code->bytes : 0, code != 0 ? code->length : 0);
    }
    kit_span(&record, component->children != 0 ? component->children->bytes : 0, component->children != 0 ? component->children->length : 0);
    return finish(engine);
}

JuiApplyStatus kit_data(JuiEngine *engine, const char *surface, const char *path, const KitBuffer *value) {
    begin(jui_record_update_data);
    kit_text(&record, surface);
    kit_text(&record, path);
    kit_span(&record, value != 0 ? value->bytes : 0, value != 0 ? value->length : 0);
    return finish(engine);
}

JuiApplyStatus kit_delete(JuiEngine *engine, const char *surface) {
    begin(jui_record_delete_surface);
    kit_text(&record, surface);
    return finish(engine);
}

JuiApplyStatus kit_input(JuiEngine *engine, uint32_t kind, const uint32_t *words, uint32_t count) {
    begin(kind);
    for (uint32_t i = 0; i < count; i++) {
        kit_word(&record, words[i]);
    }
    return finish(engine);
}

JuiApplyStatus kit_pointer(JuiEngine *engine, uint32_t phase, uint32_t left, uint32_t top) {
    uint32_t words[] = {phase, left, top, 0};
    return kit_input(engine, jui_record_pointer, words, 4);
}

JuiApplyStatus kit_click(JuiEngine *engine, uint32_t left, uint32_t top) {
    JuiApplyStatus status = kit_pointer(engine, jui_pointer_down, left, top);
    return status == jui_apply_ok ? kit_pointer(engine, jui_pointer_up, left, top) : status;
}

JuiApplyStatus kit_resize(JuiEngine *engine, uint32_t width, uint32_t height) {
    uint32_t words[] = {width, height};
    return kit_input(engine, jui_record_resize, words, 2);
}

JuiApplyStatus kit_key(JuiEngine *engine, uint32_t key) {
    return kit_input(engine, jui_record_key, &key, 1);
}

JuiApplyStatus kit_type(JuiEngine *engine, const char *text) {
    JuiApplyStatus status = jui_apply_ok;
    for (const char *cursor = text; *cursor != 0 && status == jui_apply_ok; cursor++) {
        uint32_t code_point = (uint8_t)*cursor;
        status = kit_input(engine, jui_record_text, &code_point, 1);
    }
    return status;
}

static KitBuffer *fresh(void) {
    KitBuffer *buffer = &pool[pool_next % 64];
    pool_next++;
    kit_reset(buffer);
    return buffer;
}

const KitBuffer *kit_literal(const char *text) {
    KitBuffer *code = fresh();
    kit_code_string(code, text);
    return code;
}

const KitBuffer *kit_bound(const char *path) {
    KitBuffer *code = fresh();
    kit_code_path(code, path);
    return code;
}

const KitBuffer *kit_number(int64_t value) {
    KitBuffer *code = fresh();
    kit_code_number(code, value, 0);
    return code;
}

uint32_t kit_node_of(const JuiEngine *engine, const char *identifier) {
    JuiBytes wanted = {(const uint8_t *)identifier, (uint32_t)strlen(identifier)};
    uint32_t row = jui_component_find(&engine->tables, engine->surface, wanted);
    for (uint32_t node = 0; node < engine->frame.nodes; node++) {
        if (engine->frame.row[node] == row) {
            return node;
        }
    }
    return UINT32_MAX;
}

int kit_text_is(JuiBytes bytes, const char *text) {
    return bytes.length == strlen(text) && memcmp(bytes.bytes, text, bytes.length) == 0;
}
