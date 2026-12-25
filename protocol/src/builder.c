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
    field_window = 512,
    field_call_id = 1024,
    field_call_function = 2048,
    field_error = 4096,
    field_log_component = 8192,
    field_lines = 16384,
    field_log_clear = 32768,
    kind_create = 2,
    kind_components = 4,
    kind_data = 8,
    kind_delete = 16,
    kind_call = 32,
    kind_response = 64,
    kind_log = 128,
    kind_surface = kind_create | kind_components | kind_data | kind_delete | kind_log,
    payload_slot_count = 16
};

typedef struct {
    uint8_t slot;
    uint16_t field;
    uint8_t kinds;
} NamedSlot;

static const char payload_slot_names[] =
    "surfaceId\0catalogId\0sendDataModel\0components\0dataModel\0metadata\0path\0value\0juiWindow\0functionCallId\0"
    "callFunction\0value\0error\0componentId\0lines\0clear\0";

static const NamedSlot payload_slots[payload_slot_count] = {
    {slot_surface_id, field_surface_id, kind_surface | kind_call},
    {slot_catalog_id, field_catalog_id, kind_create},
    {slot_send_data_model, field_send_data_model, kind_create},
    {slot_components, field_components, kind_create | kind_components},
    {slot_data_model, field_data_model, kind_create},
    {slot_metadata, field_metadata, kind_create},
    {slot_path, field_path, kind_data},
    {slot_value, field_value, kind_data},
    {slot_window, field_window, kind_data},
    {slot_call_id, field_call_id, kind_call | kind_response},
    {slot_call_function, field_call_function, kind_call},
    {slot_response_value, field_value, kind_response},
    {slot_response_error, field_error, kind_response},
    {slot_log_component, field_log_component, kind_log},
    {slot_lines, field_lines, kind_log},
    {slot_log_clear, field_log_clear, kind_log},
};

static const char *const kind_names[message_kind_count] = {
    "", "createSurface", "updateComponents", "updateDataModel", "deleteSurface", "callRendererFunction", "agentFunctionResponse", "juiAppendLog",
};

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
            memset(protocol->told, 0, kind == message_create_surface ? sizeof protocol->told : 0);
            protocol->message.kind = kind;
            frame->current = slot_kind;
            return 0;
        }
    }
    return batch_wrapper(protocol, frame, key) ? 0 : unknown_key(protocol, frame, "Unknown message key");
}

uint32_t envelope_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    if (frame->current == slot_version) {
        ProtocolText text = {event->text, event->length};
        protocol->message.has_version = true;
        protocol->message.version = event->kind == json_event_string ? version_find(&text) : RECORDS_NONE;
        return event->kind == json_event_string ? 0 : protocol_fail(protocol, records_code_validation_failed, "version must be a string");
    }
    if (frame->current == slot_messages) {
        return batch_list(protocol, event);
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
    const char *name = payload_slot_names;
    for (uint32_t i = 0; i < payload_slot_count; i++) {
        const NamedSlot *named = &payload_slots[i];
        if (((named->kinds >> kind) & 1) != 0 && text_is(key, name)) {
            frame->current = named->slot;
            return claim_field(protocol, named->field);
        }
        name += text_size(name) + 1;
    }
    return unknown_key(protocol, frame, "Unknown message field");
}
