#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum {
    field_version = 1,
    field_surface_id = 2,
    field_catalog_id = 4,
    field_send_data_model = 8,
    field_components = 16,
    field_data_model = 32,
    field_metadata = 64,
    field_path = 128,
    field_value = 256,
    kind_create = 2,
    kind_components = 4,
    kind_data = 8,
    kind_delete = 16,
    kind_surface = kind_create | kind_components | kind_data | kind_delete,
    payload_slot_count = 8
};

typedef struct {
    const char *name;
    uint32_t slot;
    uint32_t field;
    uint32_t kinds;
} NamedSlot;

static const NamedSlot payload_slots[payload_slot_count] = {
    {"surfaceId", slot_surface_id, field_surface_id, kind_surface},
    {"catalogId", slot_catalog_id, field_catalog_id, kind_create},
    {"sendDataModel", slot_send_data_model, field_send_data_model, kind_create},
    {"components", slot_components, field_components, kind_create | kind_components},
    {"dataModel", slot_data_model, field_data_model, kind_create},
    {"metadata", slot_metadata, field_metadata, kind_create},
    {"path", slot_path, field_path, kind_data},
    {"value", slot_value, field_value, kind_data},
};

static const char *const kind_names[message_kind_count] = {
    "", "createSurface", "updateComponents", "updateDataModel", "deleteSurface", "callRendererFunction", "agentFunctionResponse",
};

static const char *const protocol_versions[] = {"1.0"};

ProtocolFrame *frame_top(Protocol *protocol) {
    return &protocol->message.frames[protocol->message.depth];
}

ProtocolFrame *frame_push(Protocol *protocol, uint32_t context, bool is_array) {
    ProtocolMessage *message = &protocol->message;
    message->depth++;
    ProtocolFrame *frame = &message->frames[message->depth];
    memset(frame, 0, sizeof *frame);
    frame->context = context;
    frame->is_array = is_array;
    frame->segment_start = message->key_path_length;
    frame->segment_end = message->key_path_length;
    frame->current = special_none;
    for (uint32_t i = 0; i < protocol_special_count; i++) {
        frame->special_key[i] = RECORDS_NONE;
    }
    return frame;
}

void frame_pop(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    message->key_path_length = message->frames[message->depth].segment_start;
    message->depth--;
}

static bool is_container(uint32_t kind) {
    return kind == json_event_object_begin || kind == json_event_array_begin;
}

uint32_t skip_value(Protocol *protocol, uint32_t kind) {
    if (is_container(kind)) {
        frame_push(protocol, context_skip, kind == json_event_array_begin);
    }
    return 0;
}

uint32_t unknown_key(Protocol *protocol, ProtocolFrame *frame, const char *message) {
    if (protocol->strict) {
        return protocol_fail(protocol, records_code_validation_failed, message);
    }
    frame->current = slot_skip;
    return 0;
}

static uint32_t claim_field(Protocol *protocol, uint32_t field) {
    if ((protocol->message.seen & field) != 0) {
        return protocol_fail(protocol, records_code_validation_failed, "Duplicate message field");
    }
    protocol->message.seen |= field;
    return 0;
}

uint32_t envelope_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    if (text_is(key, "version")) {
        frame->current = slot_version;
        return claim_field(protocol, field_version);
    }
    for (uint32_t kind = message_create_surface; kind < message_kind_count; kind++) {
        if (text_is(key, kind_names[kind])) {
            if (protocol->message.kind != message_none) {
                return protocol_fail(protocol, records_code_validation_failed, "Message contains multiple conflicting update actions");
            }
            protocol->message.kind = kind;
            frame->current = slot_kind;
            return 0;
        }
    }
    return unknown_key(protocol, frame, "Unknown message key");
}

static uint32_t version_index(const ProtocolText *text) {
    for (uint32_t i = 0; i < sizeof protocol_versions / sizeof protocol_versions[0]; i++) {
        if (text_is(text, protocol_versions[i])) {
            return i;
        }
    }
    return RECORDS_NONE;
}

uint32_t envelope_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    if (frame->current == slot_version) {
        ProtocolText text = {event->text, event->length};
        protocol->message.has_version = true;
        protocol->message.version = event->kind == json_event_string ? version_index(&text) : RECORDS_NONE;
        return event->kind == json_event_string ? 0 : protocol_fail(protocol, records_code_validation_failed, "version must be a string");
    }
    if (frame->current == slot_kind) {
        if (event->kind != json_event_object_begin) {
            return protocol_fail(protocol, records_code_validation_failed, "Message payload must be an object");
        }
        frame_push(protocol, context_payload, false);
        return 0;
    }
    return skip_value(protocol, event->kind);
}

uint32_t payload_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    uint32_t kind = protocol->message.kind;
    if (kind == message_call_renderer_function || kind == message_agent_function_response) {
        frame->current = slot_skip;
        return 0;
    }
    for (uint32_t i = 0; i < payload_slot_count; i++) {
        const NamedSlot *named = &payload_slots[i];
        if (((named->kinds >> kind) & 1) != 0 && text_is(key, named->name)) {
            frame->current = named->slot;
            return claim_field(protocol, named->field);
        }
    }
    return unknown_key(protocol, frame, "Unknown message field");
}

uint32_t metadata_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    if (text_is(key, "extensions")) {
        frame->current = slot_extensions;
        return 0;
    }
    frame->current = slot_skip;
    return protocol_fail(protocol, records_code_validation_failed, "metadata only holds extensions");
}

uint32_t metadata_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    if (frame->current != slot_extensions) {
        return skip_value(protocol, event->kind);
    }
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "extensions must be an object");
    }
    frame_push(protocol, context_extensions, false);
    return 0;
}

uint32_t extensions_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    frame->current = slot_skip;
    if (!text_identifier(key)) {
        return protocol_fail(protocol, records_code_validation_failed, "Extension key must be a UAX #31 identifier");
    }
    return 0;
}
