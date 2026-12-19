#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { attribute_count = 4, live_count = 3 };

static const char *const attribute_names[attribute_count] = {"label", "description", "live", "hidden"};
static const char *const record_names[attribute_count] = {"@accessibility/label", "@accessibility/description", "@accessibility/live",
                                                          "@accessibility/hidden"};
static const char *const live_names[live_count] = {"off", "polite", "assertive"};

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

static uint32_t attribute_of(const ProtocolText *key) {
    for (uint32_t i = 0; i < attribute_count; i++) {
        if (text_is(key, attribute_names[i])) {
            return i;
        }
    }
    return RECORDS_NONE;
}

uint32_t accessibility_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    uint32_t attribute = attribute_of(key);
    if (attribute == RECORDS_NONE) {
        return protocol_fail(protocol, records_code_validation_failed, "Unknown accessibility attribute");
    }
    ProtocolText name = {(const uint8_t *)record_names[attribute], text_size(record_names[attribute])};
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
    uint32_t live = RECORDS_NONE;
    for (uint32_t i = 0; i < live_count && event->kind == json_event_string; i++) {
        live = text_is(&text, live_names[i]) ? i : live;
    }
    if (live == RECORDS_NONE) {
        return protocol_fail(protocol, records_code_validation_failed, "live must be off, polite or assertive");
    }
    RecordsProperty *record = property_start(protocol, records_value_number);
    if (record == NULL) {
        return protocol_fail(protocol, records_code_validation_failed, "Message exceeds the record outbox");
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
