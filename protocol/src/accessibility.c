#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { attribute_count = 4, live_count = 3, accessibility_name_cap = 32 };

static const char accessibility_prefix[] = "@accessibility/";
static const char attribute_names[] = "label\0description\0live\0hidden\0";
static const char live_names[] = "off\0polite\0assertive\0";

uint32_t accessibility_claim(Protocol *protocol) {
    ProtocolComponent *component = &protocol->message.component;
    if (component->accessibility) {
        return protocol_fail(protocol, records_code_validation_failed, "Duplicate component property");
    }
    component->accessibility = true;
    return 0;
}

uint32_t accessibility_begin(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "@accessibility must be an object");
    }
    frame_push(protocol, context_accessibility, false);
    return 0;
}

static uint32_t find_packed(const ProtocolText *key, const char *names, uint32_t count) {
    const char *cursor = names;
    for (uint32_t i = 0; i < count; i++) {
        if (text_is(key, cursor)) {
            return i;
        }
        cursor += text_size(cursor) + 1;
    }
    return RECORDS_NONE;
}

uint32_t accessibility_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    uint32_t attribute = find_packed(key, attribute_names, attribute_count);
    if (attribute == RECORDS_NONE) {
        return protocol_fail(protocol, records_code_validation_failed, "Unknown accessibility attribute");
    }
    uint8_t full[accessibility_name_cap];
    uint32_t prefix = sizeof accessibility_prefix - 1;
    memcpy(full, accessibility_prefix, prefix);
    memcpy(full + prefix, key->bytes, key->length);
    ProtocolText name = {full, prefix + key->length};
    if (component_key_taken(protocol, &name)) {
        return protocol_fail(protocol, records_code_validation_failed, "Duplicate accessibility attribute");
    }
    if (protocol->message.component.records >= protocol_property_cap || !name_set(&protocol->message.key, &name)) {
        return protocol_fail(protocol, records_code_validation_failed, "Component property cap reached");
    }
    frame->current = records_accessibility_label + attribute;
    return 0;
}

static uint32_t live_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    uint32_t live = event->kind == json_event_string ? find_packed(&text, live_names, live_count) : RECORDS_NONE;
    if (live == RECORDS_NONE) {
        return protocol_fail(protocol, records_code_validation_failed, "live must be off, polite or assertive");
    }
    RecordsProperty *record = property_start(protocol, records_value_number);
    if (record == NULL) {
        return protocol_fail(protocol, records_code_validation_failed, limit_message);
    }
    record->number = live;
    return property_done(protocol);
}

static bool textual(uint32_t attribute) {
    return attribute == records_accessibility_label || attribute == records_accessibility_description;
}

static uint32_t wrong_kind(Protocol *protocol, uint32_t attribute) {
    const char *message = textual(attribute) ? "Accessibility attribute must be a string, a binding or a call"
                                             : "Accessibility attribute must be a boolean, a binding or a call";
    return protocol_fail(protocol, records_code_validation_failed, message);
}

uint32_t accessibility_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    uint32_t attribute = frame->current;
    if (attribute == records_accessibility_live) {
        return live_value(protocol, event);
    }
    if (event->kind == json_event_object_begin) {
        return program_begin(protocol, event);
    }
    bool flag = event->kind == json_event_true || event->kind == json_event_false;
    bool fits = textual(attribute) ? event->kind == json_event_string : flag;
    return fits ? property_plain(protocol, event) : wrong_kind(protocol, attribute);
}

uint32_t accessibility_finish(Protocol *protocol) {
    const RecordsProgramWriter *program = &protocol->program;
    if (program->failed || program->op_count == 0) {
        return property_finish(protocol);
    }
    uint32_t root = program->ops[program->op_count - 1].code;
    bool dynamic = root == records_op_path || root == records_op_call || root == records_op_index;
    return dynamic ? property_finish(protocol) : wrong_kind(protocol, frame_top(protocol)->current);
}
