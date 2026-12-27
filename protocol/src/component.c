#include <stddef.h>
#include <string.h>

#include "protocol/src/writing.h"

enum { component_reserved_count = 3 };

static const char *const component_reserved[component_reserved_count] = {"@accessibility", "@metadata", "@checks"};

uint32_t component_begin(Protocol *protocol, const JsonEvent *event) {
    ProtocolComponent *component = &protocol->message.component;
    component->ident.present = false;
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "Component must be an object");
    }
    protocol->message.components++;
    component->ident.length = 0;
    component->type.present = false;
    component->type.length = 0;
    component->start = protocol->outbox.used;
    component->records = 0;
    component->properties = 0;
    component->slot = RECORDS_NONE;
    component->catalog_slot = RECORDS_NONE;
    component->key_role = role_plain;
    component->accessibility = false;
    frame_push(protocol, context_component, false);
    return 0;
}

static bool reserved_key(const ProtocolText *key) {
    if (key->length == 0 || key->bytes[0] != '@' || (key->length > 1 && key->bytes[1] == '@')) {
        return false;
    }
    for (uint32_t i = 0; i < component_reserved_count; i++) {
        if (text_is(key, component_reserved[i])) {
            return false;
        }
    }
    return true;
}

static ProtocolText record_key(const ProtocolOutbox *outbox, uint32_t position) {
    const uint8_t *bytes = outbox_view(outbox) + position;
    ProtocolText text = {NULL, 0};
    RecordsSpan span = {0, 0};
    if (outbox_record_kind(outbox, position) == records_kind_property) {
        memcpy(&span, bytes + offsetof(RecordsProperty, key_name), sizeof span);
    } else {
        memcpy(&span, bytes + offsetof(RecordsChildren, key_name), sizeof span);
    }
    text.bytes = bytes + span.offset;
    text.length = span.length;
    return text;
}

bool component_key_taken(const Protocol *protocol, const ProtocolText *key) {
    const ProtocolOutbox *outbox = &protocol->outbox;
    for (uint32_t place = protocol->message.component.start; place < outbox->used; place += outbox_record_length(outbox, place)) {
        ProtocolText taken = record_key(outbox, place);
        if (taken.length == key->length && (key->length == 0 || memcmp(taken.bytes, key->bytes, key->length) == 0)) {
            return true;
        }
    }
    return false;
}

static bool second_action(const ProtocolText *key) {
    static const char ending[] = "Action";
    uint32_t length = sizeof ending - 1;
    return key->length > length && memcmp(key->bytes + key->length - length, ending, length) == 0;
}

static uint32_t role_of(const ProtocolText *key) {
    if (text_is(key, "child")) {
        return role_child;
    }
    if (text_is(key, "@metadata")) {
        return role_metadata;
    }
    if (text_is(key, "@accessibility")) {
        return role_accessibility;
    }
    if (text_is(key, "children")) {
        return role_children;
    }
    if (text_is(key, "action")) {
        return role_action;
    }
    return second_action(key) ? role_second_action : role_plain;
}

static uint32_t property_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    ProtocolComponent *component = &protocol->message.component;
    if (reserved_key(key)) {
        return protocol_fail(protocol, records_code_invalid_reserved_key, "Unrecognized reserved key in component");
    }
    if (!name_set(&protocol->message.key, key)) {
        return protocol_fail(protocol, records_code_validation_failed, "Property key exceeds the atom caps");
    }
    if (component_key_taken(protocol, key)) {
        return protocol_fail(protocol, records_code_validation_failed, "Duplicate component property");
    }
    if (component->records >= protocol_property_cap) {
        return protocol_fail(protocol, records_code_validation_failed, "Component property cap reached");
    }
    component->entries = 0;
    component->entries_fit = 0;
    component->key_role = role_of(key);
    frame->current = slot_property;
    return component->key_role == role_accessibility ? accessibility_claim(protocol) : 0;
}

uint32_t component_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    if (text_is(key, "id")) {
        frame->current = slot_component_id;
        return 0;
    }
    if (text_is(key, "component")) {
        frame->current = slot_component_type;
        return 0;
    }
    if (text_is(key, "@catalogId") || legacy_catalog(protocol, key)) {
        frame->current = slot_component_catalog;
        return 0;
    }
    const char *envelope = legacy_envelope(protocol, key);
    if (envelope != NULL) {
        ProtocolText renamed = {(const uint8_t *)envelope, text_size(envelope)};
        return property_key(protocol, frame, &renamed);
    }
    return property_key(protocol, frame, key);
}

uint32_t component_intern(Protocol *protocol, const ProtocolText *text, uint32_t *slot) {
    uint32_t surface = protocol->message.surface == RECORDS_NONE ? surface_pending : protocol->message.surface;
    *slot = slot_intern(protocol, surface, text);
    if (*slot != RECORDS_NONE) {
        return 0;
    }
    const char *message = slot_room(protocol) ? "Component id arena cap reached" : limit_components;
    return protocol_fail(protocol, records_code_validation_failed, message);
}

static uint32_t identity_check(Protocol *protocol, bool present, const JsonEvent *event) {
    if (present) {
        return protocol_fail(protocol, records_code_validation_failed, "Duplicate component field");
    }
    if (event->kind != json_event_string) {
        return protocol_fail(protocol, records_code_validation_failed, "Component field must be a string");
    }
    if (event->length > protocol_id_cap) {
        return protocol_fail(protocol, records_code_validation_failed, "Identifier exceeds the atom caps");
    }
    return 0;
}

static uint32_t id_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolComponent *component = &protocol->message.component;
    ProtocolText text = {event->text, event->length};
    uint32_t code = identity_check(protocol, component->ident.present, event);
    if (code != 0) {
        return code;
    }
    if (!name_set(&component->ident, &text)) {
        return protocol_fail(protocol, records_code_validation_failed, "Identifier exceeds the atom caps");
    }
    if (!text_identifier(&text)) {
        return protocol_fail(protocol, records_code_validation_failed, "Component id must begin with a letter or _ and go on with letters, digits or _");
    }
    return component_intern(protocol, &text, &component->slot);
}

static uint32_t type_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolComponent *component = &protocol->message.component;
    ProtocolText text = {event->text, event->length};
    uint32_t code = identity_check(protocol, component->type.present, event);
    if (code != 0) {
        return code;
    }
    return name_set(&component->type, &text) ? 0 : protocol_fail(protocol, records_code_validation_failed, "Identifier exceeds the atom caps");
}

static uint32_t catalog_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolComponent *component = &protocol->message.component;
    ProtocolText text = {event->text, event->length};
    uint32_t code = identity_check(protocol, component->catalog_slot != RECORDS_NONE, event);
    if (code != 0) {
        return code;
    }
    component->catalog_slot = catalog_add(protocol, &text);
    return component->catalog_slot == RECORDS_NONE ? protocol_fail(protocol, records_code_validation_failed, "Catalog cap reached") : 0;
}

static uint32_t value_begin(Protocol *protocol, const JsonEvent *event) {
    bool listing = event->kind == json_event_array_begin && protocol->message.component.key_role == role_children;
    return listing ? list_begin(protocol, event) : program_begin(protocol, event);
}

uint32_t component_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    switch (frame->current) {
    case slot_component_id:
        return id_value(protocol, event);
    case slot_component_type:
        return type_value(protocol, event);
    case slot_component_catalog:
        return catalog_value(protocol, event);
    default:
        break;
    }
    if (protocol->message.component.key_role == role_accessibility) {
        return accessibility_begin(protocol, event);
    }
    if (event->kind == json_event_object_begin || event->kind == json_event_array_begin) {
        return value_begin(protocol, event);
    }
    return property_plain(protocol, event);
}

static void own_records(Protocol *protocol, uint32_t from) {
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t slot = protocol->message.component.slot;
    for (uint32_t place = from; place < outbox->used; place += outbox_record_length(outbox, place)) {
        memcpy(outbox_bytes(outbox) + place + records_header_bytes + records_size_word, &slot, sizeof slot);
    }
}

static bool write_component(Protocol *protocol) {
    ProtocolComponent *component = &protocol->message.component;
    ProtocolOutbox *outbox = &protocol->outbox;
    RecordsComponent *record = outbox_start(outbox, records_kind_component);
    if (record == NULL) {
        return false;
    }
    record->surface = RECORDS_NONE;
    record->component = component->slot;
    record->catalog = component->catalog_slot;
    record->type = RECORDS_NONE;
    record->property_count = component->properties;
    record->component_id = outbox_tail(outbox, component->ident.text, component->ident.length);
    record->type_name = outbox_tail(outbox, component->type.text, component->type.length);
    return outbox_finish(outbox);
}

uint32_t component_end(Protocol *protocol) {
    ProtocolComponent *component = &protocol->message.component;
    ProtocolOutbox *outbox = &protocol->outbox;
    uint32_t code = references_convert(protocol);
    if (code != 0) {
        return code;
    }
    uint32_t middle = outbox->used;
    if (!write_component(protocol)) {
        return outbox_is_full(protocol);
    }
    outbox_rotate(outbox, component->start, middle);
    own_records(protocol, component->start + (outbox->used - middle));
    frame_pop(protocol);
    return 0;
}
