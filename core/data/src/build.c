#include "tree.h"

#include <string.h>

enum {
    word_bytes = sizeof(uint32_t),
    mantissa_bytes = sizeof(int64_t)
};

typedef struct {
    JuiBytes input;
    uint32_t offset;
    JuiDataStatus status;
} Reader;

static void fail(Reader *reader, JuiDataStatus status) {
    if (reader->status == jui_data_ok) {
        reader->status = status;
    }
}

static JuiBytes read_span(Reader *reader, uint32_t length) {
    JuiBytes span = {0, 0};
    if (length > reader->input.length - reader->offset) {
        fail(reader, jui_data_invalid);
        return span;
    }
    span.bytes = reader->input.bytes + reader->offset;
    span.length = length;
    reader->offset += length;
    return span;
}

static uint32_t read_word(Reader *reader) {
    uint32_t value = 0;
    JuiBytes span = read_span(reader, word_bytes);
    if (span.length == word_bytes) {
        memcpy(&value, span.bytes, word_bytes);
    }
    return value;
}

static uint32_t read_tag(Reader *reader) {
    JuiBytes span = read_span(reader, 1);
    return span.length == 1 ? span.bytes[0] : 0;
}

static void read_number(JuiData *data, uint32_t node, Reader *reader) {
    JuiBytes span = read_span(reader, mantissa_bytes);
    uint32_t scale = read_tag(reader);
    if (span.length != mantissa_bytes || scale > jui_data_scale_cap) {
        fail(reader, jui_data_invalid);
        return;
    }
    memcpy(&data->number[node].mantissa, span.bytes, mantissa_bytes);
    data->number[node].scale = scale;
}

static JuiKind kind_of_tag(uint32_t tag) {
    switch (tag) {
    case jui_value_null: return jui_kind_null;
    case jui_value_true:
    case jui_value_false: return jui_kind_bool;
    case jui_value_number: return jui_kind_number;
    case jui_value_string: return jui_kind_string;
    case jui_value_object: return jui_kind_object;
    case jui_value_array: return jui_kind_array;
    default: return jui_kind_absent;
    }
}

static void read_content(JuiData *data, uint32_t node, uint32_t tag, Reader *reader) {
    if (tag == jui_value_true) {
        data->number[node].mantissa = 1;
    } else if (tag == jui_value_number) {
        read_number(data, node, reader);
    } else if (tag == jui_value_string) {
        JuiBytes text = read_span(reader, read_word(reader));
        if (reader->status == jui_data_ok && !tree_set_text(data, node, text)) {
            fail(reader, jui_data_full);
        }
    }
}

static uint32_t read_node(JuiData *data, Reader *reader, uint32_t *children) {
    uint32_t tag = read_tag(reader);
    JuiKind kind = kind_of_tag(tag);
    *children = 0;
    if (kind == jui_kind_absent) {
        fail(reader, jui_data_invalid);
        return jui_data_none;
    }
    uint32_t node = tree_alloc(data, kind);
    if (node == jui_data_none) {
        fail(reader, jui_data_full);
        return jui_data_none;
    }
    read_content(data, node, tag, reader);
    if (kind == jui_kind_object || kind == jui_kind_array) {
        *children = read_word(reader);
    }
    return node;
}

static bool attach(JuiData *data, uint32_t parent, uint32_t node, JuiBytes key) {
    if (data->kind[parent] == jui_kind_array) {
        data->slot[node] = data->count[parent];
    }
    tree_insert(data, parent, node);
    return data->kind[parent] != jui_kind_object || tree_set_key(data, node, key);
}

static JuiBytes read_key(JuiData *data, uint32_t parent, Reader *reader) {
    JuiBytes key = {0, 0};
    if (parent == jui_data_none || data->kind[parent] != jui_kind_object) {
        return key;
    }
    if (read_tag(reader) != jui_value_key) {
        fail(reader, jui_data_invalid);
        return key;
    }
    return read_span(reader, read_word(reader));
}

static uint32_t parent_at(const JuiData *data, uint32_t depth) {
    return depth > 0 ? data->build_node[depth - 1] : jui_data_none;
}

static uint32_t settle(JuiData *data, uint32_t depth, uint32_t node, uint32_t children) {
    if (depth > 0) {
        data->build_left[depth - 1]--;
    }
    if (children > 0 && depth < jui_data_segment_cap) {
        data->build_node[depth] = node;
        data->build_left[depth] = children;
        return depth + 1;
    }
    while (depth > 0 && data->build_left[depth - 1] == 0) {
        depth--;
    }
    return depth;
}

static uint32_t build_step(JuiData *data, Reader *reader, uint32_t depth, uint32_t *root) {
    uint32_t parent = parent_at(data, depth);
    JuiBytes key = read_key(data, parent, reader);
    uint32_t children = 0;
    uint32_t node = reader->status == jui_data_ok ? read_node(data, reader, &children) : jui_data_none;
    if (node == jui_data_none) {
        return 0;
    }
    if (parent == jui_data_none) {
        *root = node;
    } else if (!attach(data, parent, node, key)) {
        fail(reader, jui_data_full);
    }
    if (children > 0 && depth == jui_data_segment_cap) {
        fail(reader, jui_data_invalid);
    }
    return settle(data, depth, node, children);
}

uint32_t tree_build(JuiData *data, JuiBytes value, JuiDataStatus *status) {
    Reader reader = {value, 0, jui_data_ok};
    uint32_t root = jui_data_none;
    uint32_t depth = build_step(data, &reader, 0, &root);
    while (depth > 0 && reader.status == jui_data_ok) {
        depth = build_step(data, &reader, depth, &root);
    }
    if (reader.status == jui_data_ok && reader.offset != value.length) {
        fail(&reader, jui_data_invalid);
    }
    *status = reader.status;
    if (reader.status != jui_data_ok) {
        tree_free(data, root);
        return jui_data_none;
    }
    return root;
}
