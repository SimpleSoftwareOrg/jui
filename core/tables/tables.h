#ifndef JUI_CORE_TABLES_TABLES_H
#define JUI_CORE_TABLES_TABLES_H

#include <stdbool.h>
#include <stdint.h>

#include "core/arena/arena.h"
#include "core/data/data.h"
#include "core/sdk/sdk.h"

enum {
    jui_row_cap = 1024,
    jui_row_arena_capacity = 65536,
    jui_index_cap = 2048,
    jui_surface_cap = jui_data_surface_cap,
    jui_surface_id_bytes = 64,
    jui_catalog_basic = 0,
    jui_catalog_count = 1,
    jui_children_tag_list = 'l',
    jui_children_tag_template = 't'
};

static const uint32_t jui_row_none = UINT32_MAX;

typedef enum {
    jui_tables_ok,
    jui_tables_full,
    jui_tables_invalid,
    jui_tables_missing,
    jui_tables_exists,
    jui_tables_unknown_catalog
} JuiTablesStatus;

typedef struct {
    uint32_t surface;
    JuiBytes identifier;
    uint32_t catalog;
    uint32_t kind;
    JuiBytes slots[sdk_slot_count];
    JuiBytes children;
} JuiComponent;

typedef struct {
    uint32_t surface[jui_row_cap];
    uint32_t catalog[jui_row_cap];
    uint32_t kind[jui_row_cap];
    uint32_t hash[jui_row_cap];
    uint32_t state[jui_row_cap];
    uint32_t extent[jui_row_cap];
    uint32_t flags[jui_row_cap];
    uint32_t next_free[jui_row_cap];
    uint32_t index[jui_index_cap];
    uint32_t offsets[jui_row_cap];
    uint8_t bytes[jui_row_arena_capacity];
    JuiArena arena;
    uint32_t free_head;
    uint32_t used;
    uint32_t surface_active[jui_surface_cap];
    uint32_t surface_catalog[jui_surface_cap];
    uint32_t surface_id_length[jui_surface_cap];
    uint8_t surface_id[jui_surface_cap][jui_surface_id_bytes];
} JuiTables;

void jui_tables_init(JuiTables *tables);
uint32_t jui_catalog_slot(JuiBytes catalog_id);

JuiTablesStatus jui_surface_create(JuiTables *tables, JuiBytes surface_id, JuiBytes catalog_id, uint32_t *surface);
uint32_t jui_surface_find(const JuiTables *tables, JuiBytes surface_id);
uint32_t jui_surface_catalog(const JuiTables *tables, uint32_t surface);
JuiBytes jui_surface_id(const JuiTables *tables, uint32_t surface);
void jui_surface_delete(JuiTables *tables, uint32_t surface);

JuiTablesStatus jui_component_put(JuiTables *tables, const JuiComponent *component);
JuiTablesStatus jui_component_remove(JuiTables *tables, uint32_t surface, JuiBytes identifier);
uint32_t jui_component_find(const JuiTables *tables, uint32_t surface, JuiBytes identifier);
uint32_t jui_component_kind(const JuiTables *tables, uint32_t row);
uint32_t jui_component_catalog(const JuiTables *tables, uint32_t row);
uint32_t jui_component_surface(const JuiTables *tables, uint32_t row);
JuiBytes jui_component_id(const JuiTables *tables, uint32_t row);
JuiBytes jui_component_slot(const JuiTables *tables, uint32_t row, uint32_t slot);
JuiBytes jui_component_children(const JuiTables *tables, uint32_t row);
uint32_t jui_component_state(const JuiTables *tables, uint32_t row);
void jui_component_set_state(JuiTables *tables, uint32_t row, uint32_t state);
uint32_t jui_component_extent(const JuiTables *tables, uint32_t row);
void jui_component_set_extent(JuiTables *tables, uint32_t row, uint32_t extent);
uint32_t jui_tables_rows_used(const JuiTables *tables);

bool jui_children_next(JuiBytes children, uint32_t *offset, JuiBytes *identifier);
bool jui_children_template(JuiBytes children, JuiBytes *identifier, JuiBytes *path);

uint32_t jui_tables_mark(JuiTables *tables, uint32_t surface, JuiBytes path);
bool jui_component_dirty(const JuiTables *tables, uint32_t row);
void jui_tables_clean(JuiTables *tables);

#endif
