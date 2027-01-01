#include "internal.h"
#include "rt/conv.h"

#include <string.h>

typedef struct {
    uint32_t node;
    uint32_t depth;
} Place;

static void put(Sink *sink, const void *bytes, uint32_t length) {
    sink->counted += length;
    if (!sink->counting) {
        jui_replay_put(sink->replay, bytes, length);
    }
}

static void put_number(Sink *sink, uint64_t value) {
    do {
        uint8_t byte = (value & snapshot_number_mask) | (value > snapshot_number_mask ? snapshot_number_more : 0);
        put(sink, &byte, sizeof byte);
        value >>= snapshot_number_bits;
    } while (value > 0);
}

static void put_text(Sink *sink, JuiBytes text) {
    put_number(sink, text.length);
    put(sink, text.bytes, text.length);
}

static void put_secret(Sink *sink, JuiBytes text) {
    put_number(sink, text.length);
    sink->counted += text.length;
    if (!sink->counting) {
        jui_replay_put_veiled(sink->replay, text.bytes, text.length);
        sink->replay->secret |= text.length > 0;
    }
}

static uint64_t folded(int64_t mantissa) {
    uint64_t twice = (uint64_t)mantissa << 1;
    return mantissa < 0 ? ~twice : twice;
}

static void put_value(Sink *sink, const JuiData *data, uint32_t node) {
    JuiKind kind = jui_data_kind(data, node);
    if (jui_data_secret(data, node)) {
        put_secret(sink, jui_data_text(data, node));
    } else if (kind == jui_kind_string) {
        put_text(sink, jui_data_text(data, node));
    } else if (kind == jui_kind_array) {
        put_number(sink, jui_data_declared(data, node));
    } else if (kind == jui_kind_number) {
        JuiNumber number = jui_data_number(data, node);
        put_number(sink, folded(number.mantissa));
        put_number(sink, number.scale);
    }
}

static void put_node(Sink *sink, const JuiData *data, Place place) {
    bool indexed = jui_data_kind(data, data->parent[place.node]) == jui_kind_array;
    bool flag = jui_data_flag(data, place.node);
    uint32_t kind = jui_data_kind(data, place.node) | (indexed ? snapshot_value_indexed : 0) | (flag ? snapshot_value_true : 0);
    uint8_t head[] = {conv_low_u8(kind), conv_low_u8(place.depth)};
    put(sink, head, sizeof head);
    if (indexed) {
        put_number(sink, data->slot[place.node]);
    } else if (place.depth > 0) {
        put_text(sink, jui_data_key(data, place.node));
    }
    put_value(sink, data, place.node);
}

static Place following(const JuiData *data, Place place) {
    if (data->first[place.node] != jui_data_none) {
        return (Place){data->first[place.node], place.depth + 1};
    }
    while (place.depth > 0 && data->next[place.node] == jui_data_none) {
        place.node = data->parent[place.node];
        place.depth--;
    }
    place.node = place.depth > 0 ? data->next[place.node] : jui_data_none;
    return place;
}

static void put_nodes(Sink *sink, const JuiData *data, uint32_t top) {
    for (Place place = {top, 0}; place.node != jui_data_none; place = following(data, place)) {
        put_node(sink, data, place);
    }
}

void snapshot_data(Sink *sink, const JuiData *data, uint32_t surface) {
    Sink counter = {.counting = true};
    put_nodes(&counter, data, jui_data_root(data, surface));
    RecordsHeader header;
    if (counter.counted > 0 && sink_open(sink, &header, snapshot_values_kind, sizeof header + counter.counted)) {
        header.sequence = surface;
        jui_replay_put(sink->replay, &header, sizeof header);
        put_nodes(sink, data, jui_data_root(data, surface));
    }
}
