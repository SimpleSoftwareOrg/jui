#ifndef JUI_CORE_ENGINE_TESTS_KIT_H
#define JUI_CORE_ENGINE_TESTS_KIT_H

#include <stdint.h>

#include "core/engine/engine.h"

enum { kit_bytes = 4096 };

typedef struct {
    uint8_t bytes[kit_bytes];
    uint32_t length;
} KitBuffer;

void kit_reset(KitBuffer *buffer);
void kit_raw(KitBuffer *buffer, const void *bytes, uint32_t length);
void kit_byte(KitBuffer *buffer, uint8_t value);
void kit_word(KitBuffer *buffer, uint32_t value);
void kit_span(KitBuffer *buffer, const void *bytes, uint32_t length);
void kit_text(KitBuffer *buffer, const char *text);
JuiBytes kit_view(const KitBuffer *buffer);

void kit_code_string(KitBuffer *code, const char *text);
void kit_code_path(KitBuffer *code, const char *path);
void kit_code_number(KitBuffer *code, int64_t mantissa, uint8_t scale);
void kit_code_call(KitBuffer *code, uint8_t function, uint8_t count);

void kit_value_string(KitBuffer *value, const char *text);
void kit_value_number(KitBuffer *value, int64_t mantissa, uint8_t scale);
void kit_value_flag(KitBuffer *value, int flag);
void kit_value_open(KitBuffer *value, char tag, uint32_t count);
void kit_value_key(KitBuffer *value, const char *key);

void kit_children(KitBuffer *children, const char *const *identifiers, uint32_t count);
void kit_template(KitBuffer *children, const char *identifier, const char *path);
void kit_action(KitBuffer *action, const char *name, uint32_t count);
void kit_action_entry(KitBuffer *action, const char *key, const KitBuffer *code);

typedef struct {
    const char *identifier;
    uint32_t kind;
    const KitBuffer *slots[sdk_slot_count];
    const KitBuffer *children;
} KitComponent;

JuiApplyStatus kit_create(JuiEngine *engine, const char *surface);
JuiApplyStatus kit_put(JuiEngine *engine, const char *surface, const KitComponent *component);
JuiApplyStatus kit_data(JuiEngine *engine, const char *surface, const char *path, const KitBuffer *value);
JuiApplyStatus kit_delete(JuiEngine *engine, const char *surface);
JuiApplyStatus kit_input(JuiEngine *engine, uint32_t kind, const uint32_t *words, uint32_t count);
JuiApplyStatus kit_pointer(JuiEngine *engine, uint32_t phase, uint32_t left, uint32_t top);
JuiApplyStatus kit_click(JuiEngine *engine, uint32_t left, uint32_t top);
JuiApplyStatus kit_resize(JuiEngine *engine, uint32_t width, uint32_t height);
JuiApplyStatus kit_key(JuiEngine *engine, uint32_t key);
JuiApplyStatus kit_type(JuiEngine *engine, const char *text);

const KitBuffer *kit_literal(const char *text);
const KitBuffer *kit_bound(const char *path);
const KitBuffer *kit_number(int64_t value);
uint32_t kit_node_of(const JuiEngine *engine, const char *identifier);
int kit_text_is(JuiBytes bytes, const char *text);

#endif
