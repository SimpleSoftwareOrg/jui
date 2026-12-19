#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { index_digits_cap = 9, decimal_base = 10 };

uint32_t data_error(Protocol *protocol, const char *detail) {
    protocol->path.detail = detail;
    return records_code_data_error;
}

static bool segment_is(const ProtocolPath *path, uint32_t segment, const char *text) {
    uint32_t length = text_size(text);
    return path->length[segment] == length && memcmp(path->text + path->start[segment], text, length) == 0;
}

static bool segment_forbidden(const ProtocolPath *path, uint32_t segment) {
    return segment_is(path, segment, "__proto__") || segment_is(path, segment, "constructor") || segment_is(path, segment, "prototype");
}

static uint32_t decode_byte(Protocol *protocol, const ProtocolText *source, uint32_t *index) {
    ProtocolPath *path = &protocol->path;
    uint8_t decoded = source->bytes[*index];
    uint32_t used = path->start[path->count] + path->length[path->count];
    if (decoded == '~') {
        bool valid = *index + 1 < source->length && (source->bytes[*index + 1] == '0' || source->bytes[*index + 1] == '1');
        if (!valid) {
            return data_error(protocol, "Invalid JSON Pointer escape");
        }
        decoded = source->bytes[*index + 1] == '0' ? '~' : '/';
        (*index)++;
    }
    if (used >= protocol_data_path_cap) {
        return data_error(protocol, "Path exceeds the path cap");
    }
    path->text[used] = decoded;
    path->length[path->count]++;
    (*index)++;
    return 0;
}

static uint32_t finish_segment(Protocol *protocol) {
    ProtocolPath *path = &protocol->path;
    if (path->length[path->count] == 0) {
        return 0;
    }
    if (segment_forbidden(path, path->count)) {
        return data_error(protocol, "Forbidden path segment");
    }
    path->count++;
    return 0;
}

static uint32_t begin_segment(Protocol *protocol) {
    ProtocolPath *path = &protocol->path;
    if (path->count >= json_depth_cap) {
        return data_error(protocol, "Path has too many segments");
    }
    path->start[path->count] = path->count == 0 ? 0 : path->start[path->count - 1] + path->length[path->count - 1];
    path->length[path->count] = 0;
    return 0;
}

uint32_t path_parse(Protocol *protocol, const ProtocolText *source) {
    protocol->path.count = 0;
    uint32_t code = begin_segment(protocol);
    for (uint32_t index = 0; code == 0 && index < source->length;) {
        if (source->bytes[index] != '/') {
            code = decode_byte(protocol, source, &index);
            continue;
        }
        index++;
        code = finish_segment(protocol);
        code = code == 0 ? begin_segment(protocol) : code;
    }
    return code == 0 ? finish_segment(protocol) : code;
}

ProtocolText path_segment(const Protocol *protocol, uint32_t segment) {
    ProtocolText text = {protocol->path.text + protocol->path.start[segment], protocol->path.length[segment]};
    return text;
}

bool segment_numeric(const Protocol *protocol, uint32_t segment) {
    ProtocolText text = path_segment(protocol, segment);
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.bytes[i] < '0' || text.bytes[i] > '9') {
            return false;
        }
    }
    return text.length > 0;
}

uint32_t text_index(const ProtocolText *text, uint32_t *value) {
    *value = 0;
    for (uint32_t i = 0; i < text->length; i++) {
        if (text->bytes[i] < '0' || text->bytes[i] > '9') {
            return index_invalid;
        }
    }
    if (text->length == 0 || (text->length > 1 && text->bytes[0] == '0')) {
        return index_invalid;
    }
    if (text->length > index_digits_cap) {
        return index_too_large;
    }
    for (uint32_t i = 0; i < text->length; i++) {
        *value = *value * decimal_base + ((uint32_t)text->bytes[i] - '0');
    }
    return index_valid;
}

uint32_t segment_position(const Protocol *protocol, uint32_t array, uint32_t segment, uint32_t *position) {
    ProtocolText text = path_segment(protocol, segment);
    uint32_t parsed = text_index(&text, position);
    uint32_t declared = protocol->data.window_length[array];
    uint32_t base = protocol->data.window_base[array];
    if (parsed != index_valid) {
        return parsed;
    }
    if (*position > (declared > 0 ? declared - 1 : protocol_list_index_cap)) {
        return index_too_large;
    }
    if (*position < base) {
        return index_outside;
    }
    *position -= base;
    return index_valid;
}

uint32_t segment_index(const Protocol *protocol, uint32_t segment, uint32_t *value) {
    return segment_position(protocol, 0, segment, value);
}

uint32_t lookup_child(const Protocol *protocol, uint32_t node, uint32_t segment) {
    uint32_t index = 0;
    if (protocol->data.kind[node] == node_object) {
        ProtocolText key = path_segment(protocol, segment);
        return node_member(protocol, node, &key);
    }
    if (protocol->data.kind[node] == node_array && segment_position(protocol, node, segment, &index) == index_valid) {
        return node_child_at(protocol, node, index);
    }
    return 0;
}

uint32_t array_index(Protocol *protocol, uint32_t array, uint32_t segment, uint32_t *index) {
    uint32_t parsed = segment_position(protocol, array, segment, index);
    if (parsed == index_invalid) {
        return data_error(protocol, "List path has a non-numeric segment");
    }
    if (parsed == index_too_large) {
        return data_error(protocol, "List index exceeds the list index cap");
    }
    return parsed == index_outside ? data_error(protocol, "List index is before the window") : 0;
}

uint32_t step_existing(Protocol *protocol, uint32_t cursor, uint32_t segment, uint32_t *child) {
    uint32_t index = 0;
    uint32_t kind = protocol->data.kind[cursor];
    *child = 0;
    if (kind == node_object) {
        *child = lookup_child(protocol, cursor, segment);
        return 0;
    }
    if (kind != node_array) {
        return data_error(protocol, "Cannot set path through a primitive value");
    }
    uint32_t code = array_index(protocol, cursor, segment, &index);
    if (code == 0) {
        *child = node_child_at(protocol, cursor, index);
    }
    return code;
}

uint32_t walk_existing(Protocol *protocol, uint32_t *cursor, uint32_t *segment) {
    while (*segment + 1 < protocol->path.count) {
        uint32_t child = 0;
        uint32_t code = step_existing(protocol, *cursor, *segment, &child);
        if (code != 0) {
            return code;
        }
        if (child == 0 || protocol->data.kind[child] == node_null) {
            return 0;
        }
        *cursor = child;
        (*segment)++;
    }
    return 0;
}

uint32_t container_kind_for(const Protocol *protocol, uint32_t segment) {
    return segment_numeric(protocol, segment) ? node_array : node_object;
}
