#include <string.h>

#include "block.h"

enum {
    bind_word_shift = 5,
    bind_word_mask = 31
};

static const uint32_t hash_prime = 16777619u;

_Static_assert(jui_row_cap < jui_row_short_none, "every row number and the none mark fit a row_of entry");

static void keep_row_of(JuiTables *tables, uint32_t slot, uint32_t row) {
    tables->row_of[slot] = row & jui_row_short_none;
}

__attribute__((noinline, minsize)) uint32_t bind_slot(uint32_t value) {
    return value % jui_bind_entry_cap;
}

static uint32_t next_slot(uint32_t slot) {
    slot++;
    return slot < jui_bind_entry_cap ? slot : 0;
}

static void drop_slot(JuiBindIndex *bind, uint32_t slot) {
    uint32_t empty = slot;
    uint32_t cur = next_slot(slot);
    for (uint32_t step = 1; step < jui_bind_entry_cap; step++) {
        if (bind->row[cur] == 0) {
            break;
        }
        uint32_t home = bind_slot(bind->hash[cur]);
        if (bind_slot(cur + jui_bind_entry_cap - home) >= bind_slot(cur + jui_bind_entry_cap - empty)) {
            bind->hash[empty] = bind->hash[cur];
            bind->row[empty] = bind->row[cur];
            empty = cur;
        }
        cur = next_slot(cur);
    }
    bind->row[empty] = 0;
}

void bind_remove_row(JuiTables *tables, uint32_t row) {
    if (row >= jui_row_cap) {
        return;
    }
    JuiBindIndex *bind = &tables->bind;
    bind->wild[row >> bind_word_shift] &= ~(1u << (row & bind_word_mask));
    if ((tables->flags[row] & flag_unindexed) != 0) {
        tables->flags[row] &= UINT32_MAX - flag_unindexed;
        bind->unindexed -= bind->unindexed > 0 ? 1 : 0;
    }
    uint32_t entry = row + 1;
    for (uint32_t i = 0; i < jui_bind_entry_cap;) {
        if (bind->row[i] == entry) {
            drop_slot(bind, i);
        } else {
            i++;
        }
    }
}

bool bind_step_hash(JuiBytes path, uint32_t *offset, uint32_t *hash) {
    uint32_t pos = *offset;
    while (pos < path.length && path.bytes[pos] == '/') {
        pos++;
    }
    if (pos >= path.length) {
        return false;
    }
    uint32_t next = (*hash ^ '/') * hash_prime;
    for (; pos < path.length && path.bytes[pos] != '/'; pos++) {
        next = (next ^ path.bytes[pos]) * hash_prime;
    }
    *offset = pos;
    *hash = next;
    return true;
}

__attribute__((minsize)) void jui_tables_init(JuiTables *tables) {
    JuiArenaStorage storage = {tables->bytes, jui_row_arena_capacity, tables->offsets, jui_arena_handles};
    jui_arena_init(&tables->arena, storage);
    for (uint32_t slot = 0; slot < records_cap_component; slot++) {
        keep_row_of(tables, slot, jui_row_none);
    }
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        tables->slot_of[row] = jui_row_none;
        tables->next_free[row] = row + 1;
    }
    tables->next_free[jui_row_cap - 1] = jui_row_none;
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        tables->surface_live[surface] = false;
        tables->surface_root[surface] = jui_row_none;
    }
    tables->free_head = 0;
    tables->used = 0;
    memset(&tables->bind, 0, sizeof tables->bind);
    memset(tables->kept, UINT8_MAX, sizeof tables->kept);
}

static void forget_kept(JuiTables *tables, uint32_t row) {
    for (uint32_t i = 0; i < jui_kept_cap; i++) {
        if (tables->kept[i].owner == row) {
            tables->kept[i].owner = jui_row_none;
        }
    }
}

static uint32_t take_row(JuiTables *tables, uint32_t slot, uint32_t state) {
    uint32_t row = tables->free_head;
    if (row == jui_row_none) {
        return row;
    }
    tables->free_head = tables->next_free[row];
    tables->slot_of[row] = slot;
    keep_row_of(tables, slot, row);
    tables->state[row] = state;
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
    bind_remove_row(tables, row);
    forget_kept(tables, row);
    keep_row_of(tables, tables->slot_of[row], jui_row_none);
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

static void keep_definition(JuiTables *tables, uint32_t row, const JuiDefinition *definition) {
    bind_remove_row(tables, row);
    tables->surface[row] = definition->surface;
    tables->catalog[row] = definition->catalog;
    tables->kind[row] = definition->kind;
    tables->id_hash[row] = definition->id_hash;
    tables->flags[row] = flag_dirty;
}

static bool another(const JuiTables *tables, uint32_t row, const JuiDefinition *definition) {
    uint32_t type = (tables->catalog[row] ^ definition->catalog) | (tables->kind[row] ^ definition->kind);
    return ((tables->surface[row] ^ definition->surface) | type) != 0;
}

JuiTablesStatus jui_component_define(JuiTables *tables, const JuiDefinition *definition, uint32_t *row) {
    if (!definition_valid(tables, definition)) {
        return jui_tables_missing;
    }
    *row = jui_component_row(tables, definition->slot);
    uint32_t state = *row != jui_row_none && tables->surface[*row] == definition->surface ? tables->state[*row] : 0;
    if (*row != jui_row_none && another(tables, *row, definition)) {
        tables_give_row(tables, *row);
        *row = jui_row_none;
    }
    *row = *row != jui_row_none ? *row : take_row(tables, definition->slot, state);
    if (*row == jui_row_none || !block_clear(tables, *row)) {
        return jui_tables_full;
    }
    keep_definition(tables, *row, definition);
    tables->surface_root[definition->surface] = definition->root ? *row : tables->surface_root[definition->surface];
    return jui_tables_ok;
}

uint32_t jui_component_named(const JuiTables *tables, uint32_t surface, uint32_t id_hash) {
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        if (block_is_row(tables, row) && tables->surface[row] == surface && tables->id_hash[row] == id_hash) {
            return row;
        }
    }
    return jui_row_none;
}
