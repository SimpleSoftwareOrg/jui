#include "internal.h"

#include <string.h>

enum {
    digit_room = 10,
    decimal_base = 10,
    escape_bytes = 2
};

static const uint8_t slash[] = "/";
static const uint8_t digit_bytes[] = "0123456789";
static const uint8_t tilde_escape[] = "~0";
static const uint8_t slash_escape[] = "~1";

static bool in_array(const JuiData *data, uint32_t node) {
    return jui_data_kind(data, data->parent[node]) == jui_kind_array;
}

static uint32_t digits_of(uint32_t value, uint8_t *out) {
    uint8_t reversed[digit_room];
    uint32_t count = 0;
    do {
        reversed[count] = digit_bytes[value % decimal_base];
        value /= decimal_base;
        count++;
    } while (value > 0 && count < digit_room);
    for (uint32_t i = 0; i < count; i++) {
        out[i] = reversed[count - 1 - i];
    }
    return count;
}

static uint32_t key_length(JuiBytes key) {
    uint32_t length = key.length;
    for (uint32_t i = 0; i < key.length; i++) {
        length += key.bytes[i] == '~' || key.bytes[i] == '/' ? 1 : 0;
    }
    return length;
}

static uint32_t segment_length(const JuiData *data, uint32_t node) {
    uint8_t digits[digit_room];
    uint32_t own = in_array(data, node) ? digits_of(data->slot[node], digits) : key_length(jui_data_key(data, node));
    return 1 + own;
}

static void put_key(Sink *sink, JuiBytes key) {
    uint32_t start = 0;
    for (uint32_t i = 0; i < key.length; i++) {
        bool special = key.bytes[i] == '~' || key.bytes[i] == '/';
        if (special) {
            jui_replay_put(sink->replay, key.bytes + start, i - start);
            jui_replay_put(sink->replay, key.bytes[i] == '~' ? tilde_escape : slash_escape, escape_bytes);
            start = i + 1;
        }
    }
    jui_replay_put(sink->replay, key.bytes + start, key.length - start);
}

static void put_segment(Sink *sink, const JuiData *data, uint32_t node) {
    uint8_t digits[digit_room];
    jui_replay_put(sink->replay, slash, 1);
    if (in_array(data, node)) {
        jui_replay_put(sink->replay, digits, digits_of(data->slot[node], digits));
    } else {
        put_key(sink, jui_data_key(data, node));
    }
}

static uint32_t depth_of(const JuiData *data, uint32_t node) {
    uint32_t depth = 0;
    while (data->parent[node] != jui_data_none) {
        node = data->parent[node];
        depth++;
    }
    return depth;
}

static uint32_t path_length(const JuiData *data, uint32_t node) {
    uint32_t length = 0;
    while (data->parent[node] != jui_data_none) {
        length += segment_length(data, node);
        node = data->parent[node];
    }
    return length;
}

static void put_path(Sink *sink, const JuiData *data, uint32_t node) {
    for (uint32_t level = depth_of(data, node); level > 0; level--) {
        uint32_t ancestor = node;
        for (uint32_t step = 1; step < level; step++) {
            ancestor = data->parent[ancestor];
        }
        put_segment(sink, data, ancestor);
    }
}

static uint32_t value_of(JuiKind kind) {
    switch (kind) {
    case jui_kind_bool: return records_value_boolean;
    case jui_kind_number: return records_value_number;
    case jui_kind_string: return records_value_string;
    case jui_kind_object: return records_value_object;
    case jui_kind_array: return records_value_array;
    default: return records_value_null;
    }
}

static double number_of(const JuiData *data, uint32_t node) {
    switch (jui_data_kind(data, node)) {
    case jui_kind_bool: return jui_data_flag(data, node) ? 1 : 0;
    case jui_kind_number: return jui_number_to_double(jui_data_number(data, node));
    case jui_kind_array: return jui_data_declared(data, node);
    default: return 0;
    }
}

static RecordsSpan span_at(uint32_t offset, uint32_t length) {
    RecordsSpan span = {length > 0 ? offset : 0, length};
    return span;
}

static void write_node(Sink *sink, const JuiData *data, uint32_t surface, uint32_t node) {
    RecordsDataWrite record;
    memset(&record, 0, sizeof record);
    JuiBytes text = jui_data_text(data, node);
    uint32_t path = path_length(data, node);
    record.surface = surface;
    record.value = value_of(jui_data_kind(data, node));
    record.number = number_of(data, node);
    record.path = span_at(sizeof record, path);
    record.text = span_at(sizeof record + path, text.length);
    uint32_t length = sink_padded(sizeof record + path + text.length);
    if (sink_open(sink, &record.header, records_kind_data_write, length)) {
        jui_replay_put(sink->replay, &record, sizeof record);
        put_path(sink, data, node);
        jui_replay_put(sink->replay, text.bytes, text.length);
        sink_close(sink, sizeof record + path + text.length, length);
    }
}

static uint32_t following(const JuiData *data, uint32_t node, uint32_t top) {
    if (data->first[node] != jui_data_none) {
        return data->first[node];
    }
    while (node != top && data->next[node] == jui_data_none) {
        node = data->parent[node];
    }
    return node == top ? jui_data_none : data->next[node];
}

void snapshot_data(Sink *sink, const JuiData *data, uint32_t surface) {
    uint32_t top = jui_data_root(data, surface);
    for (uint32_t node = top; node != jui_data_none && sink->whole; node = following(data, node, top)) {
        write_node(sink, data, surface, node);
    }
}
