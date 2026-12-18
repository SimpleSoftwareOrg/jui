#include "block.h"
#include "core/expr/expr.h"

enum {
    index_mask = jui_index_cap - 1,
    flag_used = 1,
    flag_dirty = 2,
    flag_bound = 4
};

void jui_tables_init(JuiTables *tables) {
    JuiArenaStorage storage = {tables->bytes, jui_row_arena_capacity, tables->offsets, jui_row_cap};
    jui_arena_init(&tables->arena, storage);
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        tables->flags[row] = 0;
        tables->next_free[row] = row + 1 < jui_row_cap ? row + 1 : jui_row_none;
    }
    for (uint32_t slot = 0; slot < jui_index_cap; slot++) {
        tables->index[slot] = 0;
    }
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        tables->surface_active[surface] = 0;
    }
    tables->free_head = 0;
    tables->used = 0;
}

static bool is_row(const JuiTables *tables, uint32_t row) {
    return row < jui_row_cap && (tables->flags[row] & flag_used) != 0;
}

static JuiBytes row_block(const JuiTables *tables, uint32_t row) {
    JuiBytes block = {jui_arena_payload(&tables->arena, row), jui_arena_length(&tables->arena, row)};
    return block;
}

JuiBytes jui_component_slot(const JuiTables *tables, uint32_t row, uint32_t slot) {
    JuiBytes none = {0, 0};
    return is_row(tables, row) && slot < sdk_slot_count ? block_field(row_block(tables, row), slot) : none;
}

JuiBytes jui_component_children(const JuiTables *tables, uint32_t row) {
    JuiBytes none = {0, 0};
    return is_row(tables, row) ? block_field(row_block(tables, row), block_field_children) : none;
}

JuiBytes jui_component_id(const JuiTables *tables, uint32_t row) {
    JuiBytes none = {0, 0};
    return is_row(tables, row) ? block_field(row_block(tables, row), block_field_id) : none;
}

static bool same_bytes(JuiBytes left, JuiBytes right) {
    if (left.length != right.length) {
        return false;
    }
    for (uint32_t i = 0; i < left.length; i++) {
        if (left.bytes[i] != right.bytes[i]) {
            return false;
        }
    }
    return true;
}

static bool row_matches(const JuiTables *tables, uint32_t row, uint32_t surface, JuiBytes identifier) {
    return tables->surface[row] == surface && same_bytes(jui_component_id(tables, row), identifier);
}

static uint32_t index_slot(const JuiTables *tables, uint32_t surface, JuiBytes identifier) {
    uint32_t hash = block_hash(surface, identifier);
    uint32_t slot = hash & index_mask;
    for (uint32_t probe = 0; probe < jui_index_cap; probe++) {
        uint32_t entry = tables->index[slot];
        if (entry == 0 || (tables->hash[entry - 1] == hash && row_matches(tables, entry - 1, surface, identifier))) {
            return slot;
        }
        slot = (slot + 1) & index_mask;
    }
    return jui_row_none;
}

uint32_t jui_component_find(const JuiTables *tables, uint32_t surface, JuiBytes identifier) {
    uint32_t slot = index_slot(tables, surface, identifier);
    if (slot == jui_row_none || tables->index[slot] == 0) {
        return jui_row_none;
    }
    return tables->index[slot] - 1;
}

static void index_remove(JuiTables *tables, uint32_t slot) {
    uint32_t hole = slot;
    uint32_t probe = (slot + 1) & index_mask;
    tables->index[hole] = 0;
    while (tables->index[probe] != 0) {
        uint32_t home = tables->hash[tables->index[probe] - 1] & index_mask;
        if (((probe - home) & index_mask) >= ((probe - hole) & index_mask)) {
            tables->index[hole] = tables->index[probe];
            tables->index[probe] = 0;
            hole = probe;
        }
        probe = (probe + 1) & index_mask;
    }
}

static uint32_t take_row(JuiTables *tables) {
    uint32_t row = tables->free_head;
    if (row != jui_row_none) {
        tables->free_head = tables->next_free[row];
        tables->used++;
    }
    return row;
}

static void give_row(JuiTables *tables, uint32_t row) {
    jui_arena_drop(&tables->arena, row);
    tables->flags[row] = 0;
    tables->next_free[row] = tables->free_head;
    tables->free_head = row;
    tables->used--;
}

static bool has_bindings(const JuiComponent *component) {
    JuiBytes path = {0, 0};
    JuiBytes template_id = {0, 0};
    for (uint32_t slot = 0; slot < sdk_slot_count; slot++) {
        uint32_t offset = 0;
        if (jui_expr_next_path(component->slots[slot], &offset, &path)) {
            return true;
        }
    }
    return jui_children_template(component->children, &template_id, &path);
}

static void fill_row(JuiTables *tables, uint32_t row, const JuiComponent *component, uint32_t hash) {
    tables->surface[row] = component->surface;
    tables->catalog[row] = component->catalog;
    tables->kind[row] = component->kind;
    tables->hash[row] = hash;
    tables->flags[row] = flag_used | flag_dirty | (has_bindings(component) ? flag_bound : 0);
}

static bool component_valid(const JuiTables *tables, const JuiComponent *component) {
    return component->surface < jui_surface_cap && tables->surface_active[component->surface] != 0 &&
           component->identifier.length > 0 && component->catalog < jui_catalog_count;
}

static void discard(JuiTables *tables, uint32_t slot, uint32_t row) {
    if (tables->index[slot] != 0) {
        index_remove(tables, slot);
    }
    give_row(tables, row);
}

static void clear_state(JuiTables *tables, uint32_t slot, uint32_t row) {
    if (tables->index[slot] == 0) {
        tables->state[row] = 0;
        tables->extent[row] = 0;
    }
}

JuiTablesStatus jui_component_put(JuiTables *tables, const JuiComponent *component) {
    if (!component_valid(tables, component)) {
        return jui_tables_invalid;
    }
    uint32_t slot = index_slot(tables, component->surface, component->identifier);
    uint32_t row = tables->index[slot] != 0 ? tables->index[slot] - 1 : take_row(tables);
    if (row == jui_row_none) {
        return jui_tables_full;
    }
    if (!block_write(tables, row, component)) {
        discard(tables, slot, row);
        return jui_tables_full;
    }
    clear_state(tables, slot, row);
    fill_row(tables, row, component, block_hash(component->surface, component->identifier));
    tables->index[slot] = row + 1;
    return jui_tables_ok;
}

JuiTablesStatus jui_component_remove(JuiTables *tables, uint32_t surface, JuiBytes identifier) {
    uint32_t slot = index_slot(tables, surface, identifier);
    if (slot == jui_row_none || tables->index[slot] == 0) {
        return jui_tables_missing;
    }
    uint32_t row = tables->index[slot] - 1;
    index_remove(tables, slot);
    give_row(tables, row);
    return jui_tables_ok;
}

uint32_t jui_component_kind(const JuiTables *tables, uint32_t row) {
    return is_row(tables, row) ? tables->kind[row] : 0;
}

uint32_t jui_component_catalog(const JuiTables *tables, uint32_t row) {
    return is_row(tables, row) ? tables->catalog[row] : 0;
}

uint32_t jui_component_state(const JuiTables *tables, uint32_t row) {
    return is_row(tables, row) ? tables->state[row] : 0;
}

void jui_component_set_state(JuiTables *tables, uint32_t row, uint32_t state) {
    if (is_row(tables, row)) {
        tables->state[row] = state;
    }
}

uint32_t jui_tables_rows_used(const JuiTables *tables) {
    return tables->used;
}

bool jui_component_dirty(const JuiTables *tables, uint32_t row) {
    return is_row(tables, row) && (tables->flags[row] & flag_dirty) != 0;
}

void jui_tables_clean(JuiTables *tables) {
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        tables->flags[row] &= ~(uint32_t)flag_dirty;
    }
}

static bool row_bound_to(const JuiTables *tables, uint32_t row, JuiBytes written) {
    JuiBytes path = {0, 0};
    JuiBytes template_id = {0, 0};
    for (uint32_t slot = 0; slot < sdk_slot_count; slot++) {
        JuiBytes code = jui_component_slot(tables, row, slot);
        uint32_t offset = 0;
        while (jui_expr_next_path(code, &offset, &path)) {
            if (path.length > 0 && path.bytes[0] == '/' && jui_data_paths_related(path, written)) {
                return true;
            }
        }
    }
    return jui_children_template(jui_component_children(tables, row), &template_id, &path) && jui_data_paths_related(path, written);
}

uint32_t jui_tables_mark(JuiTables *tables, uint32_t surface, JuiBytes path) {
    uint32_t marked = 0;
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        bool candidate = (tables->flags[row] & flag_bound) != 0 && tables->surface[row] == surface;
        if (candidate && row_bound_to(tables, row, path)) {
            tables->flags[row] |= flag_dirty;
            marked++;
        }
    }
    return marked;
}

uint32_t jui_component_extent(const JuiTables *tables, uint32_t row) {
    return is_row(tables, row) ? tables->extent[row] : 0;
}

void jui_component_set_extent(JuiTables *tables, uint32_t row, uint32_t extent) {
    if (is_row(tables, row)) {
        tables->extent[row] = extent;
    }
}

uint32_t jui_component_surface(const JuiTables *tables, uint32_t row) {
    return is_row(tables, row) ? tables->surface[row] : jui_row_none;
}
