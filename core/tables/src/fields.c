#include <string.h>

#include "block.h"

#include "core/expr/expr.h"

static bool program_bound(JuiBytes program) {
    uint32_t position = 0;
    JuiBytes path = {0, 0};
    return jui_expr_next_path(program, &position, &path);
}

static bool row_bound(const JuiTables *tables, uint32_t row) {
    uint32_t slot = 0;
    JuiBytes path = {0, 0};
    bool bound = jui_children_template(jui_component_field(tables, row, jui_field_children), &slot, &path);
    for (uint32_t field = 0; field < sdk_slot_count && !bound; field++) {
        bound = program_bound(jui_component_field(tables, row, field));
    }
    return bound;
}

JuiTablesStatus jui_component_set(JuiTables *tables, uint32_t row, uint32_t field, JuiBytes bytes) {
    if (!block_is_row(tables, row) || field >= jui_field_count) {
        return jui_tables_invalid;
    }
    if (!block_replace(tables, row, field, bytes)) {
        return jui_tables_full;
    }
    tables->flags[row] = (tables->flags[row] & jui_note_mask) | flag_dirty | (row_bound(tables, row) ? flag_bound : 0);
    return jui_tables_ok;
}

JuiBytes jui_component_field(const JuiTables *tables, uint32_t row, uint32_t field) {
    return block_field(block_of(tables, row), field);
}

enum {
    segment_head = 2 * block_word,
    byte_bits = 8,
    seen_bytes = records_cap_component / byte_bits
};

static bool segment_at(JuiBytes children, uint32_t offset, uint32_t *key, uint32_t *count) {
    if (offset + segment_head > children.length) {
        return false;
    }
    *key = block_word_at(children.bytes + offset);
    *count = block_word_at(children.bytes + offset + block_word);
    return *count <= (children.length - offset - segment_head) / block_word;
}

static uint32_t segment_end(uint32_t offset, uint32_t count) {
    return offset + segment_head + count * block_word;
}

static bool listed(JuiBytes children) {
    return children.length >= 1 && children.bytes[0] == jui_children_tag_list;
}

uint32_t jui_children_count(JuiBytes children) {
    uint32_t total = 0;
    uint32_t key = 0;
    uint32_t count = 0;
    for (uint32_t offset = 1; listed(children) && segment_at(children, offset, &key, &count); offset = segment_end(offset, count)) {
        total += count;
    }
    return total;
}

bool jui_children_at(JuiBytes children, uint32_t position, uint32_t *slot) {
    uint32_t key = 0;
    uint32_t count = 0;
    for (uint32_t offset = 1; listed(children) && segment_at(children, offset, &key, &count); offset = segment_end(offset, count)) {
        if (position < count) {
            *slot = block_word_at(children.bytes + offset + segment_head + position * block_word);
            return true;
        }
        position -= count;
    }
    return false;
}

typedef struct {
    const JuiTables *tables;
    uint8_t *seen;
    uint32_t needed;
    JuiTablesStatus status;
} SlotScan;

typedef struct {
    uint8_t *bytes;
    uint32_t capacity;
    uint32_t used;
    SlotScan *scan;
} Writer;

static JuiTablesStatus scan_segment(SlotScan *scan, JuiBytes slots) {
    for (uint32_t i = 0; i < slots.length / block_word; i++) {
        uint32_t slot = block_word_at(slots.bytes + i * block_word);
        if (slot >= records_cap_component) {
            return jui_tables_missing;
        }
        uint32_t mask = 1u << (slot & (byte_bits - 1));
        if (jui_component_row(scan->tables, slot) == jui_row_none && (scan->seen[slot / byte_bits] & mask) == 0) {
            scan->seen[slot / byte_bits] |= mask;
            scan->needed++;
        }
    }
    return jui_tables_ok;
}

static void write_segment(Writer *out, uint32_t key, JuiBytes slots) {
    uint32_t count = slots.length / block_word;
    memcpy(out->bytes + out->used, &key, block_word);
    memcpy(out->bytes + out->used + block_word, &count, block_word);
    if (slots.length > 0) {
        memcpy(out->bytes + out->used + segment_head, slots.bytes, slots.length);
    }
}

static bool put_segment(Writer *out, uint32_t key, JuiBytes slots) {
    if (out->used > out->capacity || segment_head > out->capacity - out->used || slots.length > out->capacity - out->used - segment_head) {
        return false;
    }
    if (out->scan != 0) {
        out->scan->status = scan_segment(out->scan, slots);
        if (out->scan->status != jui_tables_ok) {
            return false;
        }
    }
    if (out->bytes != 0) {
        write_segment(out, key, slots);
    }
    out->used += segment_head + slots.length;
    return true;
}

static bool copy_segments(Writer *out, JuiBytes kept, JuiChildLocation location, bool *placed) {
    uint32_t key = 0;
    uint32_t count = 0;
    bool fits = true;
    for (uint32_t offset = 1; fits && listed(kept) && segment_at(kept, offset, &key, &count); offset = segment_end(offset, count)) {
        JuiBytes old = {kept.bytes + offset + segment_head, count * block_word};
        fits = put_segment(out, key, key == location.key ? location.slots : old);
        *placed = *placed || key == location.key;
    }
    return fits;
}

static bool fits_tables(const JuiTables *tables, uint32_t row, uint32_t needed, uint32_t merged_length) {
    if (needed > jui_row_cap - tables->used) {
        return false;
    }
    uint32_t block_length = block_replaced_length(tables, row, jui_field_children, merged_length);
    if (block_length > jui_row_block_cap) {
        return false;
    }
    JuiArenaResize resize = {row, block_length};
    return jui_arena_fits(&tables->arena, needed, block_empty_bytes(), resize);
}

JuiTablesStatus jui_children_fit(const JuiTables *tables, uint32_t row, JuiChildLocation location, JuiChildBuffer buffer) {
    if (!block_is_row(tables, row) || location.slots.length % block_word != 0) {
        return jui_tables_invalid;
    }
    if (buffer.bytes == 0 || buffer.capacity < seen_bytes) {
        return jui_tables_full;
    }
    memset(buffer.bytes, 0, seen_bytes);
    SlotScan scan = {tables, buffer.bytes, 0, jui_tables_ok};
    Writer out = {0, buffer.capacity, 1, &scan};
    bool placed = false;
    bool fits = copy_segments(&out, jui_component_field(tables, row, jui_field_children), location, &placed);
    fits = fits && (placed || put_segment(&out, location.key, location.slots));
    if (scan.status != jui_tables_ok) {
        return scan.status;
    }
    return fits && fits_tables(tables, row, scan.needed, out.used) ? jui_tables_ok : jui_tables_full;
}

JuiTablesStatus jui_children_merge(JuiTables *tables, uint32_t row, JuiChildLocation location, JuiChildBuffer buffer) {
    JuiBytes kept = jui_component_field(tables, row, jui_field_children);
    Writer out = {buffer.bytes, buffer.capacity, 1, 0};
    bool placed = false;
    bool fits = buffer.capacity > 0 && copy_segments(&out, kept, location, &placed);
    fits = fits && (placed || put_segment(&out, location.key, location.slots));
    if (!fits) {
        return jui_tables_full;
    }
    out.bytes[0] = jui_children_tag_list;
    JuiBytes bytes = {out.bytes, out.used};
    return jui_component_set(tables, row, jui_field_children, bytes);
}

bool jui_children_template(JuiBytes children, uint32_t *slot, JuiBytes *path) {
    if (children.length < 1 + block_word || children.bytes[0] != jui_children_tag_template) {
        return false;
    }
    *slot = block_word_at(children.bytes + 1);
    path->bytes = children.bytes + 1 + block_word;
    path->length = children.length - 1 - block_word;
    return true;
}

static bool program_related(JuiBytes program, JuiBytes path) {
    uint32_t position = 0;
    JuiBytes bound = {0, 0};
    while (jui_expr_next_path(program, &position, &bound)) {
        bool absolute = bound.length > 0 && bound.bytes[0] == '/';
        if (!absolute || jui_data_paths_related(bound, path)) {
            return true;
        }
    }
    return false;
}

static bool row_related(const JuiTables *tables, uint32_t row, JuiBytes path) {
    uint32_t slot = 0;
    JuiBytes list = {0, 0};
    if (jui_children_template(jui_component_field(tables, row, jui_field_children), &slot, &list)) {
        return true;
    }
    for (uint32_t field = 0; field < sdk_slot_count; field++) {
        if (program_related(jui_component_field(tables, row, field), path)) {
            return true;
        }
    }
    return false;
}

uint32_t jui_tables_mark(JuiTables *tables, uint32_t surface, JuiBytes path) {
    uint32_t marked = 0;
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        bool candidate = block_is_row(tables, row) && (tables->flags[row] & flag_bound) != 0 && tables->surface[row] == surface;
        if (candidate && row_related(tables, row, path)) {
            tables->flags[row] |= flag_dirty;
            marked++;
        }
    }
    return marked;
}
