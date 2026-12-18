#include "block.h"

JuiTablesStatus jui_surface_create(JuiTables *tables, uint32_t surface, uint32_t catalog) {
    if (surface >= jui_surface_cap) {
        return jui_tables_invalid;
    }
    if (tables->surface_live[surface]) {
        return jui_tables_exists;
    }
    if (catalog >= jui_catalog_count) {
        return jui_tables_unknown_catalog;
    }
    tables->surface_live[surface] = true;
    tables->surface_catalog[surface] = catalog;
    tables->surface_root[surface] = jui_row_none;
    return jui_tables_ok;
}

void jui_surface_delete(JuiTables *tables, uint32_t surface) {
    if (!jui_surface_live(tables, surface)) {
        return;
    }
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        if (block_is_row(tables, row) && tables->surface[row] == surface) {
            tables_give_row(tables, row);
        }
    }
    tables->surface_live[surface] = false;
    tables->surface_root[surface] = jui_row_none;
}

bool jui_surface_live(const JuiTables *tables, uint32_t surface) {
    return surface < jui_surface_cap && tables->surface_live[surface];
}

uint32_t jui_surface_catalog(const JuiTables *tables, uint32_t surface) {
    return jui_surface_live(tables, surface) ? tables->surface_catalog[surface] : jui_catalog_count;
}

uint32_t jui_surface_root(const JuiTables *tables, uint32_t surface) {
    return jui_surface_live(tables, surface) ? tables->surface_root[surface] : jui_row_none;
}

uint32_t jui_component_row(const JuiTables *tables, uint32_t slot) {
    return slot < records_cap_component ? tables->row_of[slot] : jui_row_none;
}

uint32_t jui_component_slot_id(const JuiTables *tables, uint32_t row) {
    return block_is_row(tables, row) ? tables->slot_of[row] : jui_row_none;
}

uint32_t jui_component_kind(const JuiTables *tables, uint32_t row) {
    return block_is_row(tables, row) ? tables->kind[row] : jui_row_none;
}

uint32_t jui_component_catalog(const JuiTables *tables, uint32_t row) {
    return block_is_row(tables, row) ? tables->catalog[row] : jui_catalog_count;
}

uint32_t jui_component_surface(const JuiTables *tables, uint32_t row) {
    return block_is_row(tables, row) ? tables->surface[row] : jui_row_none;
}

uint32_t jui_component_state(const JuiTables *tables, uint32_t row) {
    return block_is_row(tables, row) ? tables->state[row] : 0;
}

void jui_component_set_state(JuiTables *tables, uint32_t row, uint32_t state) {
    if (block_is_row(tables, row)) {
        tables->state[row] = state;
    }
}

uint32_t jui_component_extent(const JuiTables *tables, uint32_t row) {
    return block_is_row(tables, row) ? tables->extent[row] : 0;
}

void jui_component_set_extent(JuiTables *tables, uint32_t row, uint32_t extent) {
    if (block_is_row(tables, row)) {
        tables->extent[row] = extent;
    }
}

uint32_t jui_tables_rows_used(const JuiTables *tables) {
    return tables->used;
}

bool jui_component_dirty(const JuiTables *tables, uint32_t row) {
    return block_is_row(tables, row) && (tables->flags[row] & flag_dirty) != 0;
}

void jui_tables_clean(JuiTables *tables) {
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        tables->flags[row] &= UINT32_MAX - flag_dirty;
    }
}
