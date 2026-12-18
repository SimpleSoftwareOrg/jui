#ifndef JUI_STORE_H
#define JUI_STORE_H

#include <stdint.h>

#include "jui_codes.h"
#include "jui_limits.h"

#define JUI_NO_BLOCK 0xFFFFFFFFu
#define JUI_BLOCK_HEADER_BYTES 8u
#define JUI_ATOM_TOMBSTONE 0xFFFFu

enum jui_owner_kind {
    JUI_OWNER_ATOM = 1,
    JUI_OWNER_PROPERTY,
    JUI_OWNER_DATA_KEY,
    JUI_OWNER_DATA_VALUE
};

enum jui_component_flag {
    JUI_COMPONENT_STAGED = 1,
    JUI_COMPONENT_LIVE = 2
};

enum jui_edge_role {
    JUI_EDGE_CHILD = 1,
    JUI_EDGE_CHILDREN,
    JUI_EDGE_TEMPLATE
};

enum jui_data_kind {
    JUI_DATA_FREE = 0,
    JUI_DATA_NULL,
    JUI_DATA_FALSE,
    JUI_DATA_TRUE,
    JUI_DATA_NUMBER,
    JUI_DATA_STRING,
    JUI_DATA_OBJECT,
    JUI_DATA_ARRAY
};

enum jui_surface_flag {
    JUI_SURFACE_ACTIVE = 1,
    JUI_SURFACE_SEND_DATA_MODEL = 2
};

enum jui_arena_id {
    JUI_ARENA_VALUES = 0,
    JUI_ARENA_ATOMS,
    JUI_ARENA_COUNT
};

struct jui_arena {
    uint32_t used;
    uint32_t mark;
    uint32_t open_block;
    uint32_t high_water;
    uint32_t compactions;
};

struct jui_atoms {
    uint16_t slots[JUI_ATOM_SLOT_CAP];
    uint32_t block[JUI_ATOM_CAP + 1];
    uint16_t references[JUI_ATOM_CAP + 1];
    uint32_t stamp[JUI_ATOM_CAP + 1];
    uint16_t free_head;
    uint16_t high_water;
    uint16_t live;
    uint16_t tombstones;
};

struct jui_components {
    uint8_t surface[JUI_COMPONENT_CAP + 1];
    uint8_t flags[JUI_COMPONENT_CAP + 1];
    uint16_t id[JUI_COMPONENT_CAP + 1];
    uint16_t type[JUI_COMPONENT_CAP + 1];
    uint16_t catalog[JUI_COMPONENT_CAP + 1];
    uint16_t first_property[JUI_COMPONENT_CAP + 1];
    uint16_t property_count[JUI_COMPONENT_CAP + 1];
    uint16_t first_edge[JUI_COMPONENT_CAP + 1];
    uint16_t edge_count[JUI_COMPONENT_CAP + 1];
    uint16_t next[JUI_COMPONENT_CAP + 1];
    uint16_t slots[JUI_COMPONENT_SLOT_CAP];
    uint16_t free_head;
    uint16_t high_water;
    uint16_t live;
    uint16_t tombstones;
};

struct jui_properties {
    uint16_t owner[JUI_PROPERTY_CAP + 1];
    uint16_t key[JUI_PROPERTY_CAP + 1];
    uint32_t block[JUI_PROPERTY_CAP + 1];
    uint16_t used;
    uint16_t mark;
    uint16_t high_water;
};

struct jui_edges {
    uint16_t owner[JUI_EDGE_CAP + 1];
    uint16_t target[JUI_EDGE_CAP + 1];
    uint8_t role[JUI_EDGE_CAP + 1];
    uint16_t used;
    uint16_t mark;
    uint16_t high_water;
};

struct jui_data_nodes {
    uint8_t kind[JUI_DATA_NODE_CAP + 1];
    uint16_t parent[JUI_DATA_NODE_CAP + 1];
    uint16_t first_child[JUI_DATA_NODE_CAP + 1];
    uint16_t last_child[JUI_DATA_NODE_CAP + 1];
    uint16_t next_sibling[JUI_DATA_NODE_CAP + 1];
    uint16_t child_count[JUI_DATA_NODE_CAP + 1];
    uint32_t key_block[JUI_DATA_NODE_CAP + 1];
    uint32_t value_block[JUI_DATA_NODE_CAP + 1];
    uint16_t free_head;
    uint16_t high_water;
    uint16_t live;
    uint16_t peak_live;
};

struct jui_surfaces {
    uint16_t id[JUI_SURFACE_CAP + 1];
    uint16_t catalog[JUI_SURFACE_CAP + 1];
    uint16_t data_root[JUI_SURFACE_CAP + 1];
    uint8_t flags[JUI_SURFACE_CAP + 1];
};

struct jui_path {
    uint16_t count;
    uint16_t start[JUI_JSON_DEPTH_CAP];
    uint16_t length[JUI_JSON_DEPTH_CAP];
    char text[JUI_DATA_PATH_CAP];
};

struct jui_catalog {
    const char *catalog_id;
    const char *protocol_version;
    const char *const *component_names;
    const char *const *const *required_properties;
    uint16_t component_count;
};

struct jui_store {
    struct jui_arena arenas[JUI_ARENA_COUNT];
    uint8_t value_bytes[JUI_ARENA_BYTES];
    uint8_t atom_bytes[JUI_ATOM_ARENA_BYTES];
    struct jui_atoms atoms;
    struct jui_components components;
    struct jui_properties properties;
    struct jui_edges edges;
    struct jui_data_nodes nodes;
    struct jui_surfaces surfaces;
    struct jui_path path;
    const struct jui_catalog *catalogs[JUI_CATALOG_CAP];
    uint8_t catalog_count;
    uint8_t strict;
    uint32_t transaction;
    const char *detail;
};

void store_init(struct jui_store *store);

uint32_t arena_allocate(struct jui_store *store, const char *bytes, uint32_t length, uint8_t kind, uint16_t owner);
uint32_t arena_open(struct jui_store *store, uint8_t kind, uint16_t owner);
int arena_append(struct jui_store *store, const char *bytes, uint32_t length);
void arena_close(struct jui_store *store);
const char *arena_text(const struct jui_store *store, uint32_t block, uint32_t *length);
void arena_set_owner(struct jui_store *store, uint32_t block, uint16_t owner);
void arena_commit(struct jui_store *store);
void arena_rollback(struct jui_store *store);
uint32_t arena_free_bytes(struct jui_store *store);
uint32_t arena_used(const struct jui_store *store, uint8_t arena);

uint16_t atom_intern(struct jui_store *store, const char *text, uint32_t length);
uint16_t atom_find(const struct jui_store *store, const char *text, uint32_t length);
void atom_retain(struct jui_store *store, uint16_t atom);
void atom_release(struct jui_store *store, uint16_t atom);
const char *atom_text(const struct jui_store *store, uint16_t atom, uint32_t *length);
int atom_equals(const struct jui_store *store, uint16_t atom, const char *text);

#endif
