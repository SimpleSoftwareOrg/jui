#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static uint32_t expect_string(Protocol *protocol, const JsonEvent *event, const char *message) {
    return event->kind == json_event_string ? 0 : protocol_fail(protocol, records_code_validation_failed, message);
}

static void locate_surface(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    uint32_t found = surface_find(protocol, &message->surface_id);
    if (message->kind == message_create_surface) {
        message->surface = found == RECORDS_NONE ? surface_vacant(protocol) : RECORDS_NONE;
    } else {
        message->surface = found;
    }
}

static uint32_t surface_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    uint32_t code = expect_string(protocol, event, "surfaceId must be a string");
    if (code != 0) {
        return code;
    }
    if (!name_set(&protocol->message.surface_id, &text)) {
        return protocol_fail(protocol, records_code_validation_failed, "Identifier exceeds the atom caps");
    }
    locate_surface(protocol);
    return 0;
}

static uint32_t catalog_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    uint32_t code = expect_string(protocol, event, "catalogId must be a string");
    if (code != 0) {
        return code;
    }
    if (text.length > protocol_id_cap) {
        return protocol_fail(protocol, records_code_validation_failed, "Identifier exceeds the atom caps");
    }
    protocol->message.catalog_slot = catalog_add(protocol, &text);
    if (protocol->message.catalog_slot == RECORDS_NONE) {
        return protocol_fail(protocol, records_code_validation_failed, "Catalog cap reached");
    }
    return 0;
}

static bool is_json_pointer(const ProtocolText *text) {
    if (text->length > 0 && text->bytes[0] != '/') {
        return false;
    }
    for (uint32_t i = 0; i < text->length; i++) {
        bool escape_ok = i + 1 < text->length && (text->bytes[i + 1] == '0' || text->bytes[i + 1] == '1');
        if (text->bytes[i] == '~' && !escape_ok) {
            return false;
        }
    }
    return true;
}

static uint32_t path_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    uint32_t code = expect_string(protocol, event, "path must be a string");
    if (code != 0) {
        return code;
    }
    if (!is_json_pointer(&text)) {
        return protocol_fail(protocol, records_code_validation_failed, "path must be a JSON Pointer; begin it with /");
    }
    if (text.length > protocol_data_path_cap) {
        return protocol_fail(protocol, records_code_data_error, "Path exceeds the path cap");
    }
    if (text.length > 0) {
        memcpy(protocol->message.data_path, text.bytes, text.length);
    }
    protocol->message.data_path_length = text.length;
    protocol->message.has_path = true;
    return 0;
}

static uint32_t container_slot(Protocol *protocol, const JsonEvent *event, uint32_t context, const char *message) {
    uint32_t expected = context == context_component_list ? json_event_array_begin : json_event_object_begin;
    if (event->kind != expected) {
        return protocol_fail(protocol, records_code_validation_failed, message);
    }
    (void)frame_push(protocol, context, expected == json_event_array_begin);
    return 0;
}

static uint32_t components_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolMessage *message = &protocol->message;
    bool unknown = message->kind == message_create_surface && message->catalog_slot == RECORDS_NONE;
    message->late_catalog = message->late_catalog || unknown;
    return container_slot(protocol, event, context_component_list, "components must be an array");
}

static uint32_t send_value(Protocol *protocol, const JsonEvent *event) {
    if (event->kind != json_event_true && event->kind != json_event_false) {
        return protocol_fail(protocol, records_code_validation_failed, "sendDataModel must be a boolean");
    }
    protocol->message.send_data_model = event->kind == json_event_true;
    return 0;
}

static uint32_t data_slot(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    if (frame->current == slot_data_model && event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, "dataModel must be an object");
    }
    return data_begin(protocol, event);
}

static uint32_t object_program(Protocol *protocol, const JsonEvent *event, const char *message) {
    if (event->kind != json_event_object_begin) {
        return protocol_fail(protocol, records_code_validation_failed, message);
    }
    return program_begin(protocol, event);
}

static uint32_t payload_rest(Protocol *protocol, const ProtocolFrame *frame, const JsonEvent *event) {
    switch (frame->current) {
    case slot_window:
        return window_begin(protocol, event);
    case slot_path:
        return path_value(protocol, event);
    case slot_call_id:
        return call_id_value(protocol, event);
    case slot_call_function:
        return object_program(protocol, event, "callFunction must be an object");
    case slot_response_value:
        return response_value(protocol, event);
    case slot_response_error:
        return object_program(protocol, event, "error must be an object");
    case slot_answered_press:
        return press_answered(protocol, event);
    default:
        return log_message_value(protocol, frame, event);
    }
}

__attribute__((minsize)) uint32_t payload_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    switch (frame->current) {
    case slot_surface_id:
        return surface_value(protocol, event);
    case slot_catalog_id:
        return catalog_value(protocol, event);
    case slot_send_data_model:
        return send_value(protocol, event);
    case slot_components:
        return components_value(protocol, event);
    case slot_metadata:
        return object_program(protocol, event, "metadata must be an object");
    case slot_data_model:
    case slot_value:
        return data_slot(protocol, frame, event);
    default:
        return payload_rest(protocol, frame, event);
    }
}
