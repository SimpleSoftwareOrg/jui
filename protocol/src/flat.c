#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { number_text_room = 16, decimal_base = 10 };

typedef struct {
    uint32_t kind;
    double number;
    ProtocolText text;
} FlatValue;

static uint32_t put_byte(Protocol *protocol, uint32_t place, uint8_t byte) {
    if (place >= protocol_flat_path_cap) {
        protocol->outbox.failed = true;
        protocol->message.flat_failed = true;
        return place;
    }
    protocol->flat[place] = byte;
    return place + 1;
}

uint32_t flat_escaped(Protocol *protocol, uint32_t place, const ProtocolText *segment) {
    uint32_t length = put_byte(protocol, place, '/');
    for (uint32_t i = 0; i < segment->length; i++) {
        uint8_t byte = segment->bytes[i];
        if (byte == '~' || byte == '/') {
            length = put_byte(protocol, length, '~');
            byte = byte == '~' ? '0' : '1';
        }
        length = put_byte(protocol, length, byte);
    }
    return length;
}

uint32_t flat_index(Protocol *protocol, uint32_t place, uint32_t index) {
    static const uint8_t digit_text[] = "0123456789";
    uint8_t digits[number_text_room];
    uint32_t count = 0;
    uint32_t rest = index;
    do {
        digits[count] = digit_text[rest % decimal_base];
        rest /= decimal_base;
        count++;
    } while (rest > 0);
    uint32_t length = put_byte(protocol, place, '/');
    while (count > 0) {
        count--;
        length = put_byte(protocol, length, digits[count]);
    }
    return length;
}

static uint32_t flat_prefix(Protocol *protocol, uint32_t count) {
    uint32_t length = 0;
    for (uint32_t segment = 0; segment < count; segment++) {
        ProtocolText text = path_segment(protocol, segment);
        length = flat_escaped(protocol, length, &text);
    }
    return length;
}

static bool write_value(Protocol *protocol, uint32_t path_length, const FlatValue *value) {
    RecordsDataWrite *record = outbox_start(&protocol->outbox, records_kind_data_write);
    if (record == NULL) {
        return false;
    }
    record->surface = RECORDS_NONE;
    record->value = value->kind;
    record->number = value->number;
    record->path = outbox_tail(&protocol->outbox, protocol->flat, path_length);
    record->text = outbox_tail(&protocol->outbox, value->text.bytes, value->text.length);
    return outbox_finish(&protocol->outbox);
}

static bool write_kind(Protocol *protocol, uint32_t path_length, uint32_t kind) {
    FlatValue value = {kind, 0.0, {NULL, 0}};
    return write_value(protocol, path_length, &value);
}

static bool write_node(Protocol *protocol, uint32_t node, uint32_t path_length) {
    static const uint32_t kinds[] = {records_value_null, records_value_null, records_value_boolean, records_value_boolean,
                                     records_value_number, records_value_string, records_value_object, records_value_array};
    uint32_t kind = protocol->data.kind[node];
    FlatValue value = {kinds[kind], kind == node_true ? 1.0 : 0.0, {NULL, 0}};
    if (kind == node_array) {
        value.number = protocol->data.window_length[node];
    }
    if (kind == node_number) {
        ProtocolText text = node_value(protocol, node);
        value.number = number_parse(&text);
    }
    if (kind == node_string) {
        value.text = node_value(protocol, node);
    }
    return write_value(protocol, path_length, &value);
}

static uint32_t segment_of(Protocol *protocol, const ProtocolWalk *walk, uint32_t node) {
    uint32_t parent = protocol->data.parent[node];
    uint32_t base = walk->lengths[walk->depth - 1];
    if (protocol->data.kind[parent] == node_array) {
        return flat_index(protocol, base, protocol->data.window_base[parent] + walk->positions[walk->depth]);
    }
    ProtocolText key = node_key(protocol, node);
    return flat_escaped(protocol, base, &key);
}

static uint32_t descend(Protocol *protocol, ProtocolWalk *walk, uint32_t node) {
    uint32_t kind = protocol->data.kind[node];
    uint32_t child = kind == node_object || kind == node_array ? protocol->data.first_child[node] : 0;
    if (child != 0) {
        walk->depth++;
        walk->positions[walk->depth] = 0;
        walk->lengths[walk->depth] = segment_of(protocol, walk, child);
    }
    return child;
}

static uint32_t climb(Protocol *protocol, ProtocolWalk *walk, uint32_t node) {
    uint32_t cursor = node;
    while (cursor != walk->root) {
        uint32_t next = protocol->data.next_sibling[cursor];
        if (next != 0) {
            walk->positions[walk->depth]++;
            walk->lengths[walk->depth] = segment_of(protocol, walk, next);
            return next;
        }
        cursor = protocol->data.parent[cursor];
        walk->depth--;
    }
    return 0;
}

bool flat_tree(Protocol *protocol, uint32_t root, uint32_t path_length) {
    ProtocolWalk *walk = &protocol->walk;
    walk->depth = 0;
    walk->root = root;
    walk->lengths[0] = path_length;
    for (uint32_t node = root; node != 0;) {
        if (!write_node(protocol, node, walk->lengths[walk->depth])) {
            return false;
        }
        uint32_t child = descend(protocol, walk, node);
        node = child != 0 ? child : climb(protocol, walk, node);
    }
    return !protocol->outbox.failed;
}

static bool write_pads(Protocol *protocol, uint32_t base, uint32_t from, uint32_t until) {
    for (uint32_t i = from; i < until; i++) {
        if (!write_kind(protocol, flat_index(protocol, base, i), records_value_null)) {
            return false;
        }
    }
    return true;
}

static bool write_delete(Protocol *protocol, uint32_t path_length) {
    RecordsDataDelete *record = outbox_start(&protocol->outbox, records_kind_data_delete);
    if (record == NULL) {
        return false;
    }
    record->surface = RECORDS_NONE;
    record->path = outbox_tail(&protocol->outbox, protocol->flat, path_length);
    return outbox_finish(&protocol->outbox);
}

static bool flat_delete(Protocol *protocol, uint32_t cursor, uint32_t segment) {
    uint32_t child = 0;
    if (segment + 1 < protocol->path.count || step_existing(protocol, cursor, segment, &child) != 0 || child == 0) {
        return true;
    }
    uint32_t length = flat_prefix(protocol, protocol->path.count);
    if (protocol->data.kind[cursor] == node_object) {
        return write_delete(protocol, length);
    }
    return write_kind(protocol, length, records_value_null);
}

static bool flat_containers(Protocol *protocol, uint32_t first, uint32_t *length) {
    for (uint32_t segment = first; segment + 1 < protocol->path.count; segment++) {
        ProtocolText text = path_segment(protocol, segment);
        *length = flat_escaped(protocol, *length, &text);
        uint32_t kind = container_kind_for(protocol, segment + 1);
        uint32_t index = 0;
        bool array = kind == node_array && segment_index(protocol, segment + 1, &index) == index_valid;
        if (!write_kind(protocol, *length, kind == node_array ? records_value_array : records_value_object)) {
            return false;
        }
        if (array && !write_pads(protocol, *length, 0, index)) {
            return false;
        }
    }
    return true;
}

static bool flat_write(Protocol *protocol, uint32_t cursor, uint32_t segment, uint32_t value) {
    uint32_t length = flat_prefix(protocol, segment);
    uint32_t index = 0;
    uint32_t base = protocol->data.window_base[cursor];
    bool array = protocol->data.kind[cursor] == node_array && segment_position(protocol, cursor, segment, &index) == index_valid;
    if (array && !write_pads(protocol, length, base + protocol->data.child_count[cursor], base + index)) {
        return false;
    }
    if (!flat_containers(protocol, segment, &length)) {
        return false;
    }
    ProtocolText last = path_segment(protocol, protocol->path.count - 1);
    return flat_tree(protocol, value, flat_escaped(protocol, length, &last));
}

bool flat_update(Protocol *protocol, uint32_t root, uint32_t value) {
    if (protocol->path.count == 0) {
        return value != 0 ? flat_tree(protocol, value, 0) : write_kind(protocol, 0, records_value_object);
    }
    uint32_t cursor = root;
    uint32_t segment = 0;
    if (walk_existing(protocol, &cursor, &segment) != 0) {
        return false;
    }
    return value == 0 ? flat_delete(protocol, cursor, segment) : flat_write(protocol, cursor, segment, value);
}
