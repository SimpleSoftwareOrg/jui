#include <stddef.h>
#include <string.h>

#include "protocol/src/answer.h"

enum { first_level = 2, decimal_base = 10, index_room = 12 };

_Static_assert(sizeof ((Protocol *)0)->scratch >= protocol_answer_cap + 1024, "said_with");

static const uint8_t component_path[] = {'/', 'c', 'o', 'm', 'p', 'o', 'n', 'e', 'n', 't', 's', '/'};

static const uint8_t digit_text[] = "0123456789";

static void result_byte(ProtocolResult *result, uint8_t byte) {
    if (result->path_length < protocol_error_path_cap) {
        result->path[result->path_length] = byte;
        result->path_length++;
    }
}

static void result_bytes(ProtocolResult *result, const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        result_byte(result, bytes[i]);
    }
}

static void result_index(ProtocolResult *result, uint32_t value) {
    uint8_t digits[index_room];
    uint32_t count = 0;
    uint32_t rest = value;
    do {
        digits[count] = digit_text[rest % decimal_base];
        rest /= decimal_base;
        count++;
    } while (rest > 0);
    result_byte(result, '/');
    while (count > 0) {
        count--;
        result_byte(result, digits[count]);
    }
}

static void format_levels(Protocol *protocol, uint32_t last) {
    ProtocolMessage *message = &protocol->message;
    message->result.path_length = 0;
    for (uint32_t level = last >= first_level ? first_level : 1; level <= last; level++) {
        const ProtocolFrame *frame = &message->frames[level];
        if (frame->is_array && frame->elements > 0) {
            result_index(&message->result, frame->elements - 1);
        } else if (!frame->is_array) {
            result_bytes(&message->result, message->key_path + frame->segment_start, frame->segment_end - frame->segment_start);
        }
    }
}

static void format_path(Protocol *protocol) {
    format_levels(protocol, protocol->message.depth);
}

void path_set_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    ProtocolMessage *message = &protocol->message;
    uint32_t length = frame->segment_start;
    for (uint32_t i = 0; i <= key->length && length < protocol_error_path_cap; i++) {
        uint8_t byte = i == 0 ? '/' : key->bytes[i - 1];
        bool escaped = i > 0 && (byte == '~' || byte == '/');
        if (escaped && length + 1 < protocol_error_path_cap) {
            message->key_path[length] = '~';
            length++;
            byte = byte == '~' ? '0' : '1';
        }
        message->key_path[length] = byte;
        length++;
    }
    message->key_path_length = length;
    frame->segment_end = length;
}

static void json_compact(Protocol *protocol) {
    ProtocolJsonOut *json = &protocol->json;
    if (json->drained > 0) {
        memmove(json->bytes, json->bytes + json->drained, json->used - json->drained);
        json->used -= json->drained;
        json->drained = 0;
    }
}

bool json_room(Protocol *protocol, uint32_t needed) {
    json_compact(protocol);
    return protocol_json_outbox_bytes - protocol->json.used >= needed;
}

static void write_error_fields(ProtocolWriter *writer, const ProtocolError *error) {
    uint32_t code = error->code;
    writer_text(writer, "{\"version\":\"1.0\",\"error\":{\"code\":");
    writer_string(writer, (const uint8_t *)records_code_names[code], text_size(records_code_names[code]));
    if (error->surface != NULL) {
        writer_member(writer, "surfaceId", false);
        writer_string(writer, error->surface->bytes, error->surface->length);
    }
    bool path_required = code == records_code_validation_failed || code == records_code_unallowed_parent || code == records_code_unallowed_child;
    if (path_required || error->path.length > 0) {
        writer_member(writer, "path", false);
        writer_string(writer, error->path.bytes, error->path.length);
    }
}

ProtocolWriter json_writer(Protocol *protocol) {
    ProtocolJsonOut *json = &protocol->json;
    json_compact(protocol);
    ProtocolWriter writer = {json->bytes + json->used, protocol_json_outbox_bytes - json->used, 0, false};
    return writer;
}

void json_commit(Protocol *protocol, const ProtocolWriter *writer) {
    protocol->json.used += writer->failed ? 0 : writer->used;
}

static void write_error_line(ProtocolWriter *writer, const ProtocolError *error) {
    write_error_fields(writer, error);
    writer_member(writer, "message", false);
    writer_string(writer, error->message.bytes, error->message.length);
    writer_text(writer, "}}");
}

bool json_error_text(Protocol *protocol, const ProtocolError *error) {
    ProtocolWriter writer = json_writer(protocol);
    write_error_line(&writer, error);
    writer_text(&writer, "\n");
    json_commit(protocol, &writer);
    return !writer.failed;
}

bool json_error_synced(Protocol *protocol, const ProtocolError *error) {
    ProtocolWriter writer = json_writer(protocol);
    line_open(&writer, protocol);
    write_error_line(&writer, error);
    line_close(&writer, protocol);
    json_commit(protocol, &writer);
    return !writer.failed;
}

static void said_entries(const ProtocolComponent *component, ProtocolWriter *writer) {
    writer_text(writer, "; the list has ");
    writer_unsigned(writer, component->entries, 1);
    writer_text(writer, " entries, ");
    writer_unsigned(writer, component->entries_fit, 1);
    writer_text(writer, " fit");
    writer_text(writer, component->binds ? "; put a longer list in the data model and bind it with @path" : "");
}

static void said_needed(const Protocol *protocol, ProtocolWriter *writer) {
    writer_text(writer, "; this message needs ");
    writer_unsigned(writer, protocol->held.needed, 1);
    writer_text(writer, ", free are ");
    writer_unsigned(writer, protocol->held.free, 1);
}

static void said_component(const ProtocolMessage *message, ProtocolWriter *writer) {
    const ProtocolComponent *component = &message->component;
    bool inside = message->result.path_length > sizeof component_path && memcmp(message->result.path, component_path, sizeof component_path) == 0;
    if (!inside || !component->ident.present) {
        return;
    }
    writer_raw(writer, component->ident.text, component->ident.length);
    if (component->type.present) {
        writer_text(writer, " (");
        writer_raw(writer, component->type.text, component->type.length);
        writer_text(writer, ")");
    }
    writer_text(writer, ": ");
}

static ProtocolText said_with(const Protocol *protocol, const char *text, ProtocolWriter *writer) {
    const ProtocolMessage *message = &protocol->message;
    said_component(message, writer);
    writer_text(writer, text);
    if (text == limit_properties) {
        said_needed(protocol, writer);
    } else if (text == protocol_limits[protocol_limit_value_ops].message && message->component.entries > 0) {
        said_entries(&message->component, writer);
    }
    writer_text(writer, text[0] != 0 && message->answer_used > 0 ? "; " : "");
    writer_raw(writer, message->said, message->answer_used);
    return (ProtocolText){writer->bytes, writer->used};
}

void json_tell_left_out(Protocol *protocol) {
    if (protocol->json.left_out) {
        ProtocolWriter writer = json_writer(protocol);
        writer_text(&writer, "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":\"\","
                             "\"message\":\"Some errors were left out: too many lines wait to be sent\"}}\n");
        json_commit(protocol, &writer);
        protocol->json.left_out = writer.failed;
    }
}

void error_count(Protocol *protocol, bool written) {
    protocol->errors += written ? 1 : 0;
    protocol->refused += written ? 0 : 1;
    protocol->json.left_out = protocol->json.left_out || !written;
}

static bool write_refusal(Protocol *protocol, uint32_t code, const char *text) {
    const ProtocolMessage *message = &protocol->message;
    ProtocolText surface = name_text(&message->surface_id);
    ProtocolText path = {message->result.path, message->result.path_length};
    ProtocolWriter writer = {(uint8_t *)protocol->scratch, sizeof protocol->scratch, 0, false};
    ProtocolError error = {code, message->surface_id.present ? &surface : NULL, path, said_with(protocol, text, &writer)};
    return json_error_text(protocol, &error);
}

static void tell(Protocol *protocol, const char *text) {
    error_count(protocol, write_refusal(protocol, records_code_validation_failed, text));
}

uint32_t protocol_tell(Protocol *protocol) {
    tell(protocol, "");
    answer_open(protocol);
    return 0;
}

static void surface_lose(Protocol *protocol) {
    const ProtocolMessage *message = &protocol->message;
    if (message->kind == message_create_surface && message->surface_id.present && surface_find(protocol, &message->surface_id) == RECORDS_NONE) {
        protocol->surfaces.lost = message->surface_id;
        protocol->surfaces.lost_told = false;
    }
}

static void refuse(Protocol *protocol, uint32_t code, const char *text) {
    error_count(protocol, text == NULL || write_refusal(protocol, code, text));
    protocol->message.failed = true;
    answer_open(protocol);
    surface_lose(protocol);
    shortage_begin(protocol, code, text);
}

static uint32_t report(Protocol *protocol, uint32_t code, const char *text) {
    ProtocolMessage *message = &protocol->message;
    if (message->deferred) {
        return code;
    }
    message->result.code = code;
    message->result.message = text;
    message_rollback(protocol);
    if (message->kind == message_call_renderer_function) {
        return call_defer(protocol);
    }
    refuse(protocol, code, text);
    return code;
}

uint32_t protocol_fail(Protocol *protocol, uint32_t code, const char *message) {
    format_path(protocol);
    return report(protocol, code, message);
}

uint32_t protocol_fail_value(Protocol *protocol, uint32_t code, const char *message, const ProtocolText *argument) {
    static const uint8_t arguments[] = "/args";
    ProtocolResult *result = &protocol->message.result;
    if (!protocol->message.late_place) {
        format_levels(protocol, protocol->message.depth > 0 ? protocol->message.depth - 1 : 0);
    }
    if (argument != NULL) {
        result_bytes(result, arguments, sizeof arguments - 1);
        result_byte(result, '/');
        result_bytes(result, argument->bytes, argument->length);
    }
    return report(protocol, code, message);
}

uint32_t protocol_fail_at(Protocol *protocol, uint32_t code, const char *message, const ProtocolText *path) {
    protocol->message.result.path_length = 0;
    result_bytes(&protocol->message.result, path->bytes, path->length);
    return report(protocol, code, message);
}

static void result_component(ProtocolResult *result, const ProtocolPlace *place) {
    result->path_length = 0;
    if (place->index != RECORDS_NONE) {
        result_bytes(result, component_path, sizeof component_path - 1);
        result_index(result, place->index);
    } else {
        result_bytes(result, component_path, sizeof component_path);
        result_bytes(result, place->component.bytes, place->component.length);
    }
    result->key_start = result->path_length + 1;
}

void place_path(Protocol *protocol, const ProtocolPlace *place) {
    ProtocolResult *result = &protocol->message.result;
    result_component(result, place);
    if (place->key.length > 0) {
        result_byte(result, '/');
        result_bytes(result, place->key.bytes, place->key.length);
    }
    if (place->item != RECORDS_NONE) {
        result_index(result, place->item);
    }
}

uint32_t protocol_fail_component(Protocol *protocol, uint32_t code, const char *message, const char *field) {
    ProtocolPlace place = {protocol->message.components, {NULL, 0}, {(const uint8_t *)field, text_size(field)}, RECORDS_NONE};
    place_path(protocol, &place);
    return report(protocol, code, message);
}

static void take_place(Protocol *protocol, const ProtocolPlace *place) {
    ProtocolComponent *component = &protocol->message.component;
    component->type.present = false;
    component->ident.present = name_set(&component->ident, &place->component);
    place_path(protocol, place);
}

uint32_t protocol_fail_place(Protocol *protocol, uint32_t code, const char *message, const ProtocolPlace *place) {
    take_place(protocol, place);
    return report(protocol, code, message);
}

void protocol_tell_place(Protocol *protocol, const char *text, const ProtocolPlace *place) {
    take_place(protocol, place);
    tell(protocol, text);
}

void place_member(Protocol *protocol, const ProtocolPlace *place, const ProtocolText *member) {
    place_path(protocol, place);
    if (member->length > 0) {
        result_byte(&protocol->message.result, '/');
        result_bytes(&protocol->message.result, member->bytes, member->length);
    }
}

uint32_t protocol_fail_here(Protocol *protocol) {
    return report(protocol, records_code_validation_failed, "");
}
