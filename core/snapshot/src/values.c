#include "internal.h"
#include "rt/conv.h"

#include <string.h>

enum {
    decimal_base = 10,
    path_room = 2 * jui_data_path_bytes + jui_data_segment_cap,
    number_bits = 64
};

typedef struct {
    JuiBytes rest;
    bool whole;
} Reader;

typedef struct {
    uint8_t bytes[path_room];
    uint32_t ends[jui_data_segment_cap + 1];
    uint32_t length;
    uint32_t deepest;
    bool fits;
} Path;

static uint8_t take_byte(Reader *reader) {
    reader->whole = reader->whole && reader->rest.length > 0;
    if (!reader->whole) {
        return 0;
    }
    uint8_t byte = reader->rest.bytes[0];
    reader->rest.bytes++;
    reader->rest.length--;
    return byte;
}

static uint64_t take_number(Reader *reader) {
    uint64_t value = 0;
    uint8_t byte = snapshot_number_more;
    for (uint32_t shift = 0; (byte & snapshot_number_more) != 0 && shift < number_bits; shift += snapshot_number_bits) {
        byte = take_byte(reader);
        value |= (uint64_t)(byte & snapshot_number_mask) << shift;
    }
    reader->whole = reader->whole && (byte & snapshot_number_more) == 0;
    return value;
}

static uint32_t take_below(Reader *reader, uint32_t limit) {
    uint64_t value = take_number(reader);
    reader->whole = reader->whole && value <= limit;
    return reader->whole ? conv_low_u32(value) : 0;
}

static JuiBytes take_text(Reader *reader) {
    uint32_t length = take_below(reader, UINT32_MAX);
    reader->whole = reader->whole && length <= reader->rest.length;
    JuiBytes text = {reader->rest.bytes, reader->whole ? length : 0};
    reader->rest.bytes += text.length;
    reader->rest.length -= text.length;
    return text;
}

static void add(Path *path, uint8_t byte) {
    path->fits = path->fits && path->length < path_room;
    if (path->fits) {
        path->bytes[path->length] = byte;
        path->length++;
    }
}

static void add_key(Path *path, JuiBytes key) {
    for (uint32_t i = 0; i < key.length; i++) {
        bool special = key.bytes[i] == '~' || key.bytes[i] == '/';
        if (special) {
            add(path, '~');
        }
        add(path, special ? (key.bytes[i] == '~' ? '0' : '1') : key.bytes[i]);
    }
}

static void add_index(Path *path, uint32_t index) {
    uint32_t unit = 1;
    while (index / unit >= decimal_base) {
        unit *= decimal_base;
    }
    for (; unit > 0; unit /= decimal_base) {
        add(path, '0' + index / unit % decimal_base);
    }
}

static void take_path(Reader *reader, Path *path, bool indexed) {
    uint32_t depth = take_byte(reader);
    reader->whole = reader->whole && depth <= jui_data_segment_cap && depth <= path->deepest;
    path->deepest = depth + 1;
    if (!reader->whole || depth == 0) {
        path->length = 0;
        return;
    }
    path->length = path->ends[depth - 1];
    add(path, '/');
    if (indexed) {
        add_index(path, take_below(reader, jui_data_length_cap));
    } else {
        add_key(path, take_text(reader));
    }
    path->ends[depth] = path->length;
}

static int64_t unfolded(uint64_t value) {
    int64_t half = (value >> 1) & INT64_MAX;
    return (value & 1) != 0 ? -half - 1 : half;
}

static JuiScalar take_value(Reader *reader, uint32_t head) {
    JuiScalar value = {head & snapshot_value_kind, (head & snapshot_value_true) != 0, {0, 0}, {0, 0}};
    if (value.kind == jui_kind_string) {
        value.text = take_text(reader);
    } else if (value.kind == jui_kind_array) {
        value.number.scale = take_below(reader, jui_data_length_cap);
    } else if (value.kind == jui_kind_number) {
        value.number.mantissa = unfolded(take_number(reader));
        value.number.scale = take_below(reader, jui_data_scale_cap);
    }
    reader->whole = reader->whole && value.kind >= jui_kind_null && value.kind <= jui_kind_array;
    return value;
}

bool snapshot_data_restore(JuiEngine *engine, uint32_t surface, JuiBytes bytes) {
    static Path path;
    memset(&path, 0, sizeof path);
    path.fits = true;
    Reader reader = {bytes, true};
    while (reader.whole && reader.rest.length > 0) {
        uint32_t head = take_byte(&reader);
        take_path(&reader, &path, (head & snapshot_value_indexed) != 0);
        JuiScalar value = take_value(&reader, head);
        JuiBytes place = {path.bytes, path.length};
        reader.whole = reader.whole && path.fits && jui_frame_data_put(engine, surface, place, &value) == jui_apply_ok;
    }
    return reader.whole;
}
