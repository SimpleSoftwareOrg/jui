#ifndef JUI_CORE_TABLES_TABLES_H
#define JUI_CORE_TABLES_TABLES_H

#ifndef JUI_FRAME_COST
#if defined(JUI_ROW_CAP) || defined(JUI_ROW_ARENA_CAPACITY)
JUI_FRAME_COST_REQUIRED_FOR_ROW_CAPS;
#endif
#endif
#ifndef JUI_ROW_CAP
#define JUI_ROW_CAP 512
#endif
#ifndef JUI_ROW_ARENA_CAPACITY
#define JUI_ROW_ARENA_CAPACITY 81920
#endif

#include <stdbool.h>
#include <stdint.h>

#include "core/arena/arena.h"
#include "core/data/data.h"
#include "core/sdk/sdk.h"
#include "records/records.h"

enum {
    jui_row_cap = JUI_ROW_CAP,
    jui_row_arena_capacity = JUI_ROW_ARENA_CAPACITY,
    jui_row_block_cap = 16384,
    jui_bind_entry_cap = 1024,
    jui_bind_words = jui_row_cap / 32,
    jui_surface_cap = records_cap_surface,
    jui_kept_cap = 4,
    jui_kept_words = 18,
    jui_catalog_basic = 0,
    jui_catalog_count = 1 + records_cap_catalog,
    jui_field_children = sdk_slot_count,
    jui_field_accessibility = sdk_slot_count + 1,
    jui_field_count = sdk_slot_count + 2,
    jui_arena_handles = jui_row_cap + jui_surface_cap,
    jui_children_tag_list = 'l',
    jui_children_tag_template = 't',
    jui_kind_pending = 65535,
    jui_row_short_none = UINT16_MAX
};

typedef enum {
    jui_note_unknown_type = 4,
    jui_note_cyclic = 8,
    jui_note_event_shift = 8,
    jui_note_event = 31 << jui_note_event_shift,
    jui_note_fixed = 8192,
    jui_note_unheld = 16384,
    jui_note_unread = 1 << 16,
    jui_note_unread_told = 1 << 17,
    jui_note_unshown = 1 << 18,
    jui_note_unshown_told = 1 << 19,
    jui_note_mask = jui_note_unknown_type | jui_note_cyclic | jui_note_event | jui_note_fixed | jui_note_unheld |
                    jui_note_unread | jui_note_unread_told | jui_note_unshown | jui_note_unshown_told
} JuiNote;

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
    uint32_t slot;
    uint32_t catalog;
    uint32_t kind;
    bool root;
    uint32_t id_hash;
} JuiDefinition;

typedef struct {
    uint32_t hash[jui_bind_entry_cap];
    uint16_t row[jui_bind_entry_cap];
    uint32_t wild[jui_bind_words];
    uint16_t unindexed;
    uint32_t overflows;
    uint32_t fallbacks;
    uint32_t last_visited;
} JuiBindIndex;

typedef struct {
    uint32_t words[jui_kept_words];
    uint32_t owner;
    uint32_t item;
} JuiKept;

typedef struct {
    uint16_t row_of[records_cap_component];
    uint32_t slot_of[jui_row_cap];
    uint32_t surface[jui_row_cap];
    uint32_t catalog[jui_row_cap];
    uint32_t kind[jui_row_cap];
    uint32_t id_hash[jui_row_cap];
    uint32_t state[jui_row_cap];
    JuiKept kept[jui_kept_cap];
    uint32_t flags[jui_row_cap];
    uint32_t next_free[jui_row_cap];
    uint32_t offsets[jui_arena_handles];
    uint8_t bytes[jui_row_arena_capacity];
    uint8_t staging[jui_row_block_cap];
    JuiArena arena;
    uint32_t free_head;
    uint32_t used;
    bool surface_live[jui_surface_cap];
    uint32_t surface_catalog[jui_surface_cap];
    uint32_t surface_root[jui_surface_cap];
    JuiBindIndex bind;
} JuiTables;

void jui_tables_init(JuiTables *tables);

__attribute__((warn_unused_result)) JuiTablesStatus jui_surface_create(JuiTables *tables, uint32_t surface, uint32_t catalog);
void jui_surface_delete(JuiTables *tables, uint32_t surface);
__attribute__((warn_unused_result)) bool jui_surface_live(const JuiTables *tables, uint32_t surface);
__attribute__((warn_unused_result)) uint32_t jui_surface_catalog(const JuiTables *tables, uint32_t surface);
__attribute__((warn_unused_result)) uint32_t jui_surface_root(const JuiTables *tables, uint32_t surface);
__attribute__((warn_unused_result)) JuiTablesStatus jui_surface_set_metadata_raw(JuiTables *tables, uint32_t surface,
                                                                                 const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) JuiBytes jui_surface_metadata(const JuiTables *tables, uint32_t surface);

__attribute__((warn_unused_result)) JuiTablesStatus jui_component_define(JuiTables *tables, const JuiDefinition *definition, uint32_t *row);
__attribute__((warn_unused_result)) JuiTablesStatus jui_component_set(JuiTables *tables, uint32_t row, uint32_t field, JuiBytes bytes);
__attribute__((warn_unused_result)) uint32_t jui_component_row(const JuiTables *tables, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t jui_component_slot_id(const JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) uint32_t jui_component_kind(const JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) uint32_t jui_component_catalog(const JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) uint32_t jui_component_surface(const JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) uint32_t jui_component_named(const JuiTables *tables, uint32_t surface, uint32_t id_hash);
__attribute__((warn_unused_result)) JuiBytes jui_component_field(const JuiTables *tables, uint32_t row, uint32_t field);
__attribute__((warn_unused_result)) uint32_t jui_component_state(const JuiTables *tables, uint32_t row);
void jui_component_set_state(JuiTables *tables, uint32_t row, uint32_t state);
__attribute__((warn_unused_result)) uint32_t jui_tables_rows_used(const JuiTables *tables);

__attribute__((warn_unused_result)) uint32_t jui_children_count_raw(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool jui_children_at_raw(const uint8_t *bytes, uint32_t length, uint32_t position, uint32_t *slot);
typedef struct {
    uint8_t *bytes;
    uint32_t capacity;
} JuiChildBuffer;

typedef struct {
    uint32_t key;
    JuiBytes slots;
} JuiChildLocation;

__attribute__((warn_unused_result)) JuiTablesStatus jui_children_fit(const JuiTables *tables, uint32_t row, JuiChildLocation location,
                                                                     JuiChildBuffer buffer);
__attribute__((warn_unused_result)) JuiTablesStatus jui_children_merge(JuiTables *tables, uint32_t row, JuiChildLocation location,
                                                                       JuiChildBuffer buffer);
__attribute__((warn_unused_result)) bool jui_children_template_raw(const uint8_t *bytes, uint32_t length, uint32_t *slot, JuiBytes *path);

__attribute__((warn_unused_result)) uint32_t jui_tables_mark_raw(JuiTables *tables, uint32_t surface, const uint8_t *bytes,
                                                                 uint32_t length);
__attribute__((warn_unused_result)) bool jui_component_reads_raw(const JuiTables *tables, uint32_t row, const uint8_t *bytes,
                                                                 uint32_t length);
__attribute__((warn_unused_result)) bool jui_component_dirty(const JuiTables *tables, uint32_t row);
__attribute__((warn_unused_result)) bool jui_component_noted(const JuiTables *tables, uint32_t row, JuiNote note);
void jui_component_note(JuiTables *tables, uint32_t row, JuiNote note);
__attribute__((warn_unused_result)) uint32_t jui_component_event(const JuiTables *tables, uint32_t row);
void jui_component_touch(JuiTables *tables, uint32_t row);
void jui_tables_clean(JuiTables *tables);

__attribute__((warn_unused_result)) static inline JuiTablesStatus jui_surface_set_metadata(JuiTables *tables, uint32_t surface,
                                                                                           JuiBytes metadata) {
    return jui_surface_set_metadata_raw(tables, surface, metadata.bytes, metadata.length);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_children_count(JuiBytes children) {
    return jui_children_count_raw(children.bytes, children.length);
}

__attribute__((warn_unused_result)) static inline bool jui_children_at(JuiBytes children, uint32_t position, uint32_t *slot) {
    return jui_children_at_raw(children.bytes, children.length, position, slot);
}

__attribute__((warn_unused_result)) static inline bool jui_children_template(JuiBytes children, uint32_t *slot, JuiBytes *path) {
    return jui_children_template_raw(children.bytes, children.length, slot, path);
}

__attribute__((warn_unused_result)) static inline uint32_t jui_tables_mark(JuiTables *tables, uint32_t surface, JuiBytes path) {
    return jui_tables_mark_raw(tables, surface, path.bytes, path.length);
}

__attribute__((warn_unused_result)) static inline bool jui_component_reads(const JuiTables *tables, uint32_t row, JuiBytes path) {
    return jui_component_reads_raw(tables, row, path.bytes, path.length);
}

#endif
