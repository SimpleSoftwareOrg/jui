#include <string.h>

#include "block.h"

#include "core/expr/expr.h"

enum {
    bit_word_shift = 5,
    bit_word_mask = 31,
    update_passes = 2
};

static const uint32_t bind_hash_basis = 2166136261u;
static const uint32_t bind_hash_prime = 16777619u;

static void bit_set(uint32_t *words, uint32_t row) {
    words[row >> bit_word_shift] |= 1u << (row & bit_word_mask);
}

static bool bit_get(const uint32_t *words, uint32_t row) {
    return (words[row >> bit_word_shift] & (1u << (row & bit_word_mask))) != 0;
}

static uint32_t surface_seed(uint32_t surface) {
    return (bind_hash_basis ^ surface) * bind_hash_prime;
}

static uint16_t as_entry(uint32_t value) {
    uint16_t out = 0;
    memcpy(&out, &value, sizeof out);
    return out;
}

static uint32_t next_slot(uint32_t slot) {
    slot++;
    return slot < jui_bind_entry_cap ? slot : 0;
}

static bool insert_entry(JuiBindIndex *bind, uint32_t key, uint32_t row) {
    uint32_t entry = row + 1;
    uint32_t slot = bind_slot(key);
    for (uint32_t step = 0; step < jui_bind_entry_cap - 1; step++) {
        if (bind->row[slot] == 0) {
            bind->hash[slot] = key;
            bind->row[slot] = as_entry(entry);
            return true;
        }
        if (bind->hash[slot] == key && bind->row[slot] == entry) {
            return true;
        }
        slot = next_slot(slot);
    }
    return false;
}

static bool index_path_steps(JuiBindIndex *bind, uint32_t row, uint32_t surface, JuiBytes path) {
    uint32_t offset = 0;
    uint32_t hash = surface_seed(surface);
    uint32_t prev = 0;
    bool have = false;
    for (;;) {
        bool more = bind_step_hash(path, &offset, &hash);
        if (have && !insert_entry(bind, more ? (prev & ~1u) : (prev | 1u), row)) {
            return false;
        }
        if (!more) {
            if (!have) {
                bit_set(bind->wild, row);
            }
            return true;
        }
        prev = hash;
        have = true;
    }
}

static bool index_path(JuiBindIndex *bind, uint32_t row, uint32_t surface, JuiBytes path) {
    if (path.length == 0 || path.bytes[0] != '/') {
        bit_set(bind->wild, row);
        return true;
    }
    return index_path_steps(bind, row, surface, path);
}

static bool index_row_fields(JuiTables *tables, uint32_t row, bool *bound) {
    uint32_t slot = 0;
    JuiBytes path = {0, 0};
    if (jui_children_template(jui_component_field(tables, row, jui_field_children), &slot, &path)) {
        bit_set(tables->bind.wild, row);
        *bound = true;
        return true;
    }
    for (uint32_t field = 0; field < sdk_slot_count; field++) {
        JuiBytes program = jui_component_field(tables, row, field);
        uint32_t position = 0;
        while (jui_expr_next_path(program, &position, &path)) {
            *bound = true;
            if (!index_path(&tables->bind, row, tables->surface[row], path)) {
                return false;
            }
        }
    }
    return true;
}

bool bind_update_row(JuiTables *tables, uint32_t row) {
    bool bound = false;
    bool failed = false;
    for (uint32_t pass = 0; pass < update_passes; pass++) {
        bind_remove_row(tables, row);
        if (failed || index_row_fields(tables, row, &bound)) {
            break;
        }
        failed = true;
    }
    if (failed) {
        tables->flags[row] |= flag_unindexed;
        tables->bind.unindexed++;
        tables->bind.overflows++;
    }
    return bound;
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

static bool reads_path(JuiBytes bound, JuiBytes path) {
    if (bound.length > 0 && bound.bytes[0] == '/') {
        return jui_data_paths_related(bound, path);
    }
    uint32_t start = path.length > bound.length ? path.length - bound.length : 0;
    return start > 0 && path.bytes[start - 1] == '/' && memcmp(path.bytes + start, bound.bytes, bound.length) == 0;
}

bool jui_component_reads_raw(const JuiTables *tables, uint32_t row, const uint8_t *bytes, uint32_t length) {
    JuiBytes path = {bytes, length};
    bool reads = false;
    for (uint32_t field = 0; field < sdk_slot_count; field++) {
        JuiBytes program = jui_component_field(tables, row, field);
        JuiBytes bound = {0, 0};
        uint32_t position = 0;
        while (jui_expr_next_path(program, &position, &bound)) {
            reads = reads || reads_path(bound, path);
        }
    }
    return reads;
}

typedef struct {
    JuiTables *tables;
    uint32_t surface;
    JuiBytes path;
    uint32_t seen[jui_bind_words];
    uint32_t marked;
} MarkState;

static void mark_row(MarkState *state, uint32_t row) {
    if (bit_get(state->seen, row)) {
        return;
    }
    bit_set(state->seen, row);
    JuiTables *tables = state->tables;
    tables->bind.last_visited++;
    bool candidate = block_is_row(tables, row) && (tables->flags[row] & flag_bound) != 0 && tables->surface[row] == state->surface;
    if (candidate && row_related(tables, row, state->path)) {
        tables->flags[row] |= flag_dirty;
        state->marked++;
    }
}

static void visit_bucket(MarkState *state, uint32_t key) {
    const JuiBindIndex *bind = &state->tables->bind;
    uint32_t slot = bind_slot(key);
    for (uint32_t step = 0; step < jui_bind_entry_cap; step++) {
        if (bind->row[slot] == 0) {
            break;
        }
        if (bind->hash[slot] == key) {
            mark_row(state, (uint32_t)bind->row[slot] - 1);
        }
        slot = next_slot(slot);
    }
}

static void mark_prefixes(MarkState *state, uint32_t offset, uint32_t hash) {
    uint32_t key = hash | 1u;
    for (;;) {
        visit_bucket(state, key);
        if (bind_step_hash(state->path, &offset, &hash)) {
            key = hash | 1u;
        } else if ((key & 1u) != 0) {
            key = hash & ~1u;
        } else {
            break;
        }
    }
}

uint32_t jui_tables_mark_raw(JuiTables *tables, uint32_t surface, const uint8_t *bytes, uint32_t length) {
    tables->bind.last_visited = 0;
    uint32_t offset = 0;
    uint32_t hash = surface_seed(surface);
    MarkState state = {tables, surface, {bytes, length}, {0}, 0};
    bool scan_all = tables->bind.unindexed > 0;
    if (scan_all) {
        tables->bind.fallbacks++;
    } else if (bind_step_hash(state.path, &offset, &hash)) {
        mark_prefixes(&state, offset, hash);
    } else {
        scan_all = true;
    }
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        if (scan_all || bit_get(tables->bind.wild, row)) {
            mark_row(&state, row);
        }
    }
    return state.marked;
}
