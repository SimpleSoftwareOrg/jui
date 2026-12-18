#include "jui_tables.h"

#define COMPONENT_SLOT_MASK (JUI_COMPONENT_SLOT_CAP - 1)
#define COMPONENT_TOMBSTONE 0xFFFFu

uint16_t component_allocate(struct jui_store *store)
{
    struct jui_components *components = &store->components;
    uint16_t row = components->free_head;
    if (row != 0) {
        components->free_head = components->next[row];
    } else if (components->high_water <= JUI_COMPONENT_CAP) {
        row = components->high_water++;
    } else {
        return 0;
    }
    components->surface[row] = 0;
    components->flags[row] = JUI_COMPONENT_STAGED;
    components->id[row] = 0;
    components->type[row] = 0;
    components->catalog[row] = 0;
    components->first_property[row] = store->properties.used;
    components->property_count[row] = 0;
    components->first_edge[row] = store->edges.used;
    components->edge_count[row] = 0;
    components->next[row] = 0;
    return row;
}

static void release_row_atoms(struct jui_store *store, uint16_t row)
{
    struct jui_components *components = &store->components;
    uint16_t index;
    atom_release(store, components->id[row]);
    atom_release(store, components->type[row]);
    atom_release(store, components->catalog[row]);
    for (index = 0; index < components->property_count[row]; index++) {
        atom_release(store, store->properties.key[components->first_property[row] + index]);
    }
    for (index = 0; index < components->edge_count[row]; index++) {
        atom_release(store, store->edges.target[components->first_edge[row] + index]);
    }
}

void component_release(struct jui_store *store, uint16_t row)
{
    struct jui_components *components = &store->components;
    if (components->flags[row] & JUI_COMPONENT_LIVE) {
        components->live--;
    }
    release_row_atoms(store, row);
    components->flags[row] = 0;
    components->property_count[row] = 0;
    components->edge_count[row] = 0;
    components->next[row] = components->free_head;
    components->free_head = row;
}

static uint32_t component_hash(uint8_t surface, uint16_t id)
{
    return ((uint32_t)surface * 2654435761u ^ (uint32_t)id * 40503u) & COMPONENT_SLOT_MASK;
}

static int row_matches(const struct jui_store *store, uint16_t row, uint8_t surface, uint16_t id)
{
    return store->components.surface[row] == surface && store->components.id[row] == id;
}

uint16_t component_find(const struct jui_store *store, uint8_t surface, uint16_t id)
{
    uint32_t slot = component_hash(surface, id);
    uint32_t probes;
    for (probes = 0; probes < JUI_COMPONENT_SLOT_CAP; probes++) {
        uint16_t row = store->components.slots[slot];
        if (row == 0) {
            return 0;
        }
        if (row != COMPONENT_TOMBSTONE && row_matches(store, row, surface, id)) {
            return row;
        }
        slot = (slot + 1) & COMPONENT_SLOT_MASK;
    }
    return 0;
}

static void place_row(struct jui_store *store, uint16_t row)
{
    uint32_t slot = component_hash(store->components.surface[row], store->components.id[row]);
    while (store->components.slots[slot] != 0 && store->components.slots[slot] != COMPONENT_TOMBSTONE) {
        slot = (slot + 1) & COMPONENT_SLOT_MASK;
    }
    if (store->components.slots[slot] == COMPONENT_TOMBSTONE) {
        store->components.tombstones--;
    }
    store->components.slots[slot] = row;
}

static void rebuild_component_slots(struct jui_store *store)
{
    uint16_t row;
    uint32_t slot;
    for (slot = 0; slot < JUI_COMPONENT_SLOT_CAP; slot++) {
        store->components.slots[slot] = 0;
    }
    store->components.tombstones = 0;
    for (row = 1; row < store->components.high_water; row++) {
        if (store->components.flags[row] & JUI_COMPONENT_LIVE) {
            place_row(store, row);
        }
    }
}

int component_index_insert(struct jui_store *store, uint16_t row)
{
    struct jui_components *components = &store->components;
    if ((uint32_t)(components->live + components->tombstones + 1) * 4 > JUI_COMPONENT_SLOT_CAP * 3) {
        rebuild_component_slots(store);
    }
    components->flags[row] = JUI_COMPONENT_LIVE;
    components->live++;
    place_row(store, row);
    return 1;
}

void component_index_remove(struct jui_store *store, uint16_t row)
{
    uint32_t slot = component_hash(store->components.surface[row], store->components.id[row]);
    uint32_t probes;
    for (probes = 0; probes < JUI_COMPONENT_SLOT_CAP; probes++) {
        uint16_t found = store->components.slots[slot];
        if (found == 0) {
            return;
        }
        if (found == row) {
            store->components.slots[slot] = COMPONENT_TOMBSTONE;
            store->components.tombstones++;
            return;
        }
        slot = (slot + 1) & COMPONENT_SLOT_MASK;
    }
}

uint16_t component_find_property(const struct jui_store *store, uint16_t row, uint16_t key)
{
    uint16_t first = store->components.first_property[row];
    uint16_t index;
    for (index = 0; index < store->components.property_count[row]; index++) {
        if (store->properties.key[first + index] == key) {
            return (uint16_t)(first + index);
        }
    }
    return 0;
}

static void move_property(struct jui_store *store, uint16_t from, uint16_t to)
{
    struct jui_properties *properties = &store->properties;
    properties->owner[to] = properties->owner[from];
    properties->key[to] = properties->key[from];
    properties->block[to] = properties->block[from];
    if (properties->block[to] != JUI_NO_BLOCK) {
        arena_set_owner(store, properties->block[to], to);
    }
}

static uint16_t live_property_run(const struct jui_store *store, uint16_t property)
{
    uint16_t row = store->properties.owner[property];
    if (!store_property_is_live(store, property) || store->components.first_property[row] != property) {
        return 0;
    }
    return store->components.property_count[row];
}

static void compact_properties(struct jui_store *store)
{
    struct jui_properties *properties = &store->properties;
    uint16_t read = 1;
    uint16_t write = 1;
    uint16_t new_mark = properties->mark;
    while (read < properties->used) {
        uint16_t run = live_property_run(store, read);
        uint16_t index;
        if (read == properties->mark) {
            new_mark = write;
        }
        if (run == 0) {
            read++;
            continue;
        }
        store->components.first_property[properties->owner[read]] = write;
        for (index = 0; index < run; index++) {
            move_property(store, (uint16_t)(read + index), (uint16_t)(write + index));
        }
        read = (uint16_t)(read + run);
        write = (uint16_t)(write + run);
    }
    if (properties->mark >= properties->used) {
        new_mark = write;
    }
    properties->used = write;
    properties->mark = new_mark;
}

uint16_t property_append(struct jui_store *store, uint16_t row, uint16_t key)
{
    struct jui_properties *properties = &store->properties;
    uint16_t property;
    if (properties->used > JUI_PROPERTY_CAP) {
        compact_properties(store);
    }
    if (properties->used > JUI_PROPERTY_CAP) {
        return 0;
    }
    if (store->components.property_count[row] == 0) {
        store->components.first_property[row] = properties->used;
    }
    property = properties->used++;
    properties->owner[property] = row;
    properties->key[property] = key;
    properties->block[property] = JUI_NO_BLOCK;
    store->components.property_count[row]++;
    if (properties->used > properties->high_water) {
        properties->high_water = properties->used;
    }
    return property;
}

void properties_commit(struct jui_store *store)
{
    store->properties.mark = store->properties.used;
}

void properties_rollback(struct jui_store *store)
{
    store->properties.used = store->properties.mark;
}

static int edge_is_live(const struct jui_store *store, uint16_t edge)
{
    uint16_t row = store->edges.owner[edge];
    if (row == 0 || store->components.flags[row] == 0) {
        return 0;
    }
    return edge >= store->components.first_edge[row] &&
           edge < store->components.first_edge[row] + store->components.edge_count[row];
}

static uint16_t live_edge_run(const struct jui_store *store, uint16_t edge)
{
    uint16_t row = store->edges.owner[edge];
    if (!edge_is_live(store, edge) || store->components.first_edge[row] != edge) {
        return 0;
    }
    return store->components.edge_count[row];
}

static void compact_edges(struct jui_store *store)
{
    struct jui_edges *edges = &store->edges;
    uint16_t read = 1;
    uint16_t write = 1;
    uint16_t new_mark = edges->mark;
    while (read < edges->used) {
        uint16_t run = live_edge_run(store, read);
        uint16_t index;
        if (read == edges->mark) {
            new_mark = write;
        }
        if (run == 0) {
            read++;
            continue;
        }
        store->components.first_edge[edges->owner[read]] = write;
        for (index = 0; index < run; index++) {
            edges->owner[write + index] = edges->owner[read + index];
            edges->target[write + index] = edges->target[read + index];
            edges->role[write + index] = edges->role[read + index];
        }
        read = (uint16_t)(read + run);
        write = (uint16_t)(write + run);
    }
    if (edges->mark >= edges->used) {
        new_mark = write;
    }
    edges->used = write;
    edges->mark = new_mark;
}

uint16_t edge_append(struct jui_store *store, uint16_t row, uint16_t target, uint8_t role)
{
    struct jui_edges *edges = &store->edges;
    uint16_t edge;
    if (edges->used > JUI_EDGE_CAP) {
        compact_edges(store);
    }
    if (edges->used > JUI_EDGE_CAP) {
        return 0;
    }
    if (store->components.edge_count[row] == 0) {
        store->components.first_edge[row] = edges->used;
    }
    edge = edges->used++;
    edges->owner[edge] = row;
    edges->target[edge] = target;
    edges->role[edge] = role;
    store->components.edge_count[row]++;
    if (edges->used > edges->high_water) {
        edges->high_water = edges->used;
    }
    return edge;
}

void edges_commit(struct jui_store *store)
{
    store->edges.mark = store->edges.used;
}

void edges_rollback(struct jui_store *store)
{
    store->edges.used = store->edges.mark;
}

uint8_t surface_find(const struct jui_store *store, uint16_t id)
{
    uint8_t surface;
    for (surface = 1; surface <= JUI_SURFACE_CAP; surface++) {
        if ((store->surfaces.flags[surface] & JUI_SURFACE_ACTIVE) && store->surfaces.id[surface] == id) {
            return surface;
        }
    }
    return 0;
}

uint8_t surface_allocate(struct jui_store *store)
{
    uint8_t surface;
    for (surface = 1; surface <= JUI_SURFACE_CAP; surface++) {
        if (!(store->surfaces.flags[surface] & JUI_SURFACE_ACTIVE)) {
            return surface;
        }
    }
    return 0;
}
