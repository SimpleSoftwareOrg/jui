#include <string.h>

#include "block.h"

void jui_tables_init(JuiTables *tables) {
    JuiArenaStorage storage = {tables->bytes, jui_row_arena_capacity, tables->offsets, jui_arena_handles};
    jui_arena_init(&tables->arena, storage);
    for (uint32_t slot = 0; slot < records_cap_component; slot++) {
        tables->row_of[slot] = jui_row_none;
    }
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        tables->slot_of[row] = jui_row_none;
        tables->next_free[row] = row + 1 < jui_row_cap ? row + 1 : jui_row_none;
    }
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        tables->surface_live[surface] = false;
        tables->surface_root[surface] = jui_row_none;
    }
    tables->free_head = 0;
    tables->used = 0;
}

static uint32_t take_row(JuiTables *tables, uint32_t slot) {
    uint32_t row = tables->free_head;
    if (row == jui_row_none) {
        return row;
    }
    tables->free_head = tables->next_free[row];
    tables->slot_of[row] = slot;
    tables->row_of[slot] = row;
    tables->state[row] = 0;
    tables->extent[row] = 0;
    tables->used++;
    return row;
}

void tables_give_row(JuiTables *tables, uint32_t row) {
    if (!block_is_row(tables, row)) {
        return;
    }
    uint32_t surface = tables->surface[row];
    if (surface < jui_surface_cap && tables->surface_root[surface] == row) {
        tables->surface_root[surface] = jui_row_none;
    }
    tables->row_of[tables->slot_of[row]] = jui_row_none;
    tables->slot_of[row] = jui_row_none;
    jui_arena_drop(&tables->arena, row);
    tables->next_free[row] = tables->free_head;
    tables->free_head = row;
    tables->used--;
}

static bool definition_valid(const JuiTables *tables, const JuiDefinition *definition) {
    return definition->surface < jui_surface_cap && tables->surface_live[definition->surface] &&
           definition->slot < records_cap_component;
}

JuiTablesStatus jui_component_define(JuiTables *tables, const JuiDefinition *definition, uint32_t *row) {
    if (!definition_valid(tables, definition)) {
        return jui_tables_missing;
    }
    *row = tables->row_of[definition->slot];
    if (*row != jui_row_none && tables->surface[*row] != definition->surface) {
        tables_give_row(tables, *row);
    }
    *row = tables->row_of[definition->slot] != jui_row_none ? tables->row_of[definition->slot] : take_row(tables, definition->slot);
    if (*row == jui_row_none || !block_clear(tables, *row)) {
        return jui_tables_full;
    }
    tables->surface[*row] = definition->surface;
    tables->catalog[*row] = definition->catalog;
    tables->kind[*row] = definition->kind;
    tables->flags[*row] = flag_dirty;
    tables->surface_root[definition->surface] = definition->root ? *row : tables->surface_root[definition->surface];
    return jui_tables_ok;
}
