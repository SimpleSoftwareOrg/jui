#include "jui_tables.h"

#include <string.h>

#define ATOM_SLOT_MASK (JUI_ATOM_SLOT_CAP - 1)

void store_init(struct jui_store *store)
{
    memset(store, 0, sizeof *store);
    store->arenas[JUI_ARENA_VALUES].open_block = JUI_NO_BLOCK;
    store->arenas[JUI_ARENA_ATOMS].open_block = JUI_NO_BLOCK;
    store->atoms.high_water = 1;
    store->components.high_water = 1;
    store->nodes.high_water = 1;
    store->properties.used = 1;
    store->properties.mark = 1;
    store->edges.used = 1;
    store->edges.mark = 1;
}

static uint8_t *arena_bytes(struct jui_store *store, uint8_t arena)
{
    return arena == JUI_ARENA_ATOMS ? store->atom_bytes : store->value_bytes;
}

static const uint8_t *arena_bytes_const(const struct jui_store *store, uint8_t arena)
{
    return arena == JUI_ARENA_ATOMS ? store->atom_bytes : store->value_bytes;
}

static uint32_t arena_capacity(uint8_t arena)
{
    return arena == JUI_ARENA_ATOMS ? JUI_ATOM_ARENA_BYTES : JUI_ARENA_BYTES;
}

uint32_t arena_used(const struct jui_store *store, uint8_t arena)
{
    return store->arenas[arena].used;
}

static void read_header(const struct jui_store *store, uint8_t arena, uint32_t header, uint32_t *length,
                        uint16_t *owner, uint8_t *kind)
{
    const uint8_t *bytes = arena_bytes_const(store, arena) + header;
    memcpy(length, bytes, sizeof *length);
    memcpy(owner, bytes + 4, sizeof *owner);
    *kind = bytes[6];
}

static void write_header(struct jui_store *store, uint8_t arena, uint32_t header, uint32_t length, uint16_t owner,
                         uint8_t kind)
{
    uint8_t *bytes = arena_bytes(store, arena) + header;
    memcpy(bytes, &length, sizeof length);
    memcpy(bytes + 4, &owner, sizeof owner);
    bytes[6] = kind;
    bytes[7] = 0;
}

int store_property_is_live(const struct jui_store *store, uint16_t property)
{
    uint16_t row;
    if (property == 0 || property >= store->properties.used) {
        return 0;
    }
    row = store->properties.owner[property];
    if (row == 0 || row > JUI_COMPONENT_CAP || store->components.flags[row] == 0) {
        return 0;
    }
    return property >= store->components.first_property[row] &&
           property < store->components.first_property[row] + store->components.property_count[row];
}

static int node_is_live(const struct jui_store *store, uint16_t node)
{
    return node != 0 && node <= JUI_DATA_NODE_CAP && store->nodes.kind[node] != JUI_DATA_FREE;
}

static uint32_t *owner_reference(struct jui_store *store, uint8_t kind, uint16_t owner)
{
    switch (kind) {
    case JUI_OWNER_ATOM:
        return owner != 0 && owner <= JUI_ATOM_CAP && store->atoms.references[owner] > 0 ? &store->atoms.block[owner] : NULL;
    case JUI_OWNER_PROPERTY:
        return store_property_is_live(store, owner) ? &store->properties.block[owner] : NULL;
    case JUI_OWNER_DATA_KEY:
        return node_is_live(store, owner) ? &store->nodes.key_block[owner] : NULL;
    case JUI_OWNER_DATA_VALUE:
        return node_is_live(store, owner) ? &store->nodes.value_block[owner] : NULL;
    default:
        return NULL;
    }
}

static uint32_t block_size(const struct jui_store *store, uint8_t arena, uint32_t header, uint32_t length)
{
    if (header == store->arenas[arena].open_block) {
        return store->arenas[arena].used - header;
    }
    return JUI_BLOCK_HEADER_BYTES + length;
}

static void arena_compact(struct jui_store *store, uint8_t arena)
{
    struct jui_arena *state = &store->arenas[arena];
    uint8_t *bytes = arena_bytes(store, arena);
    uint32_t read = 0;
    uint32_t write = 0;
    uint32_t new_mark = state->mark;
    uint32_t new_open = JUI_NO_BLOCK;
    while (read < state->used) {
        uint32_t length;
        uint16_t owner;
        uint8_t kind;
        uint32_t size;
        uint32_t *reference;
        read_header(store, arena, read, &length, &owner, &kind);
        size = block_size(store, arena, read, length);
        if (read == state->mark) {
            new_mark = write;
        }
        reference = owner_reference(store, kind, owner);
        if (reference != NULL && *reference == read + JUI_BLOCK_HEADER_BYTES) {
            memmove(bytes + write, bytes + read, size);
            *reference = write + JUI_BLOCK_HEADER_BYTES;
            if (read == state->open_block) {
                new_open = write;
            }
            write += size;
        }
        read += size;
    }
    if (state->mark >= state->used) {
        new_mark = write;
    }
    state->used = write;
    state->mark = new_mark;
    state->open_block = new_open;
    state->compactions++;
}

static int arena_reserve(struct jui_store *store, uint8_t arena, uint32_t length)
{
    uint32_t capacity = arena_capacity(arena);
    if (length <= capacity - store->arenas[arena].used) {
        return 1;
    }
    arena_compact(store, arena);
    return length <= capacity - store->arenas[arena].used;
}

static void note_high_water(struct jui_arena *state)
{
    if (state->used > state->high_water) {
        state->high_water = state->used;
    }
}

static uint32_t allocate_in(struct jui_store *store, uint8_t arena, const char *bytes, uint32_t length, uint8_t kind,
                            uint16_t owner)
{
    struct jui_arena *state = &store->arenas[arena];
    uint32_t header;
    if (state->open_block != JUI_NO_BLOCK) {
        return JUI_NO_BLOCK;
    }
    if (length > arena_capacity(arena) || !arena_reserve(store, arena, JUI_BLOCK_HEADER_BYTES + length)) {
        return JUI_NO_BLOCK;
    }
    header = state->used;
    write_header(store, arena, header, length, owner, kind);
    if (length > 0) {
        memcpy(arena_bytes(store, arena) + header + JUI_BLOCK_HEADER_BYTES, bytes, length);
    }
    state->used += JUI_BLOCK_HEADER_BYTES + length;
    note_high_water(state);
    return header + JUI_BLOCK_HEADER_BYTES;
}

uint32_t arena_allocate(struct jui_store *store, const char *bytes, uint32_t length, uint8_t kind, uint16_t owner)
{
    return allocate_in(store, JUI_ARENA_VALUES, bytes, length, kind, owner);
}

uint32_t arena_open(struct jui_store *store, uint8_t kind, uint16_t owner)
{
    struct jui_arena *state = &store->arenas[JUI_ARENA_VALUES];
    uint32_t header;
    if (!arena_reserve(store, JUI_ARENA_VALUES, JUI_BLOCK_HEADER_BYTES)) {
        return JUI_NO_BLOCK;
    }
    header = state->used;
    write_header(store, JUI_ARENA_VALUES, header, 0, owner, kind);
    state->used += JUI_BLOCK_HEADER_BYTES;
    state->open_block = header;
    note_high_water(state);
    return header + JUI_BLOCK_HEADER_BYTES;
}

int arena_append(struct jui_store *store, const char *bytes, uint32_t length)
{
    struct jui_arena *state = &store->arenas[JUI_ARENA_VALUES];
    if (length > JUI_ARENA_BYTES || !arena_reserve(store, JUI_ARENA_VALUES, length)) {
        return 0;
    }
    memcpy(store->value_bytes + state->used, bytes, length);
    state->used += length;
    note_high_water(state);
    return 1;
}

void arena_close(struct jui_store *store)
{
    struct jui_arena *state = &store->arenas[JUI_ARENA_VALUES];
    uint32_t header = state->open_block;
    uint32_t length;
    uint16_t owner;
    uint8_t kind;
    if (header == JUI_NO_BLOCK) {
        return;
    }
    read_header(store, JUI_ARENA_VALUES, header, &length, &owner, &kind);
    write_header(store, JUI_ARENA_VALUES, header, state->used - header - JUI_BLOCK_HEADER_BYTES, owner, kind);
    state->open_block = JUI_NO_BLOCK;
}

static const char *text_in(const struct jui_store *store, uint8_t arena, uint32_t block, uint32_t *length)
{
    uint16_t owner;
    uint8_t kind;
    read_header(store, arena, block - JUI_BLOCK_HEADER_BYTES, length, &owner, &kind);
    return (const char *)arena_bytes_const(store, arena) + block;
}

const char *arena_text(const struct jui_store *store, uint32_t block, uint32_t *length)
{
    return text_in(store, JUI_ARENA_VALUES, block, length);
}

void arena_set_owner(struct jui_store *store, uint32_t block, uint16_t owner)
{
    uint32_t length;
    uint16_t old_owner;
    uint8_t kind;
    read_header(store, JUI_ARENA_VALUES, block - JUI_BLOCK_HEADER_BYTES, &length, &old_owner, &kind);
    write_header(store, JUI_ARENA_VALUES, block - JUI_BLOCK_HEADER_BYTES, length, owner, kind);
}

void arena_commit(struct jui_store *store)
{
    uint8_t arena;
    arena_close(store);
    for (arena = 0; arena < JUI_ARENA_COUNT; arena++) {
        store->arenas[arena].mark = store->arenas[arena].used;
    }
}

void arena_rollback(struct jui_store *store)
{
    uint8_t arena;
    for (arena = 0; arena < JUI_ARENA_COUNT; arena++) {
        store->arenas[arena].open_block = JUI_NO_BLOCK;
        store->arenas[arena].used = store->arenas[arena].mark;
    }
}

uint32_t arena_free_bytes(struct jui_store *store)
{
    if (store->arenas[JUI_ARENA_VALUES].used * 4 > JUI_ARENA_BYTES * 3) {
        arena_compact(store, JUI_ARENA_VALUES);
    }
    return JUI_ARENA_BYTES - store->arenas[JUI_ARENA_VALUES].used;
}

static uint32_t hash_text(const char *text, uint32_t length)
{
    uint32_t hash = 2166136261u;
    uint32_t index;
    for (index = 0; index < length; index++) {
        hash = (hash ^ (uint8_t)text[index]) * 16777619u;
    }
    return hash;
}

const char *atom_text(const struct jui_store *store, uint16_t atom, uint32_t *length)
{
    return text_in(store, JUI_ARENA_ATOMS, store->atoms.block[atom], length);
}

static int atom_matches(const struct jui_store *store, uint16_t atom, const char *text, uint32_t length)
{
    uint32_t stored_length;
    const char *stored = atom_text(store, atom, &stored_length);
    return stored_length == length && memcmp(stored, text, length) == 0;
}

int atom_equals(const struct jui_store *store, uint16_t atom, const char *text)
{
    return atom != 0 && atom_matches(store, atom, text, (uint32_t)strlen(text));
}

static uint32_t find_slot(const struct jui_store *store, const char *text, uint32_t length)
{
    uint32_t slot = hash_text(text, length) & ATOM_SLOT_MASK;
    uint32_t probes;
    for (probes = 0; probes < JUI_ATOM_SLOT_CAP; probes++) {
        uint16_t atom = store->atoms.slots[slot];
        if (atom == 0) {
            return JUI_ATOM_SLOT_CAP;
        }
        if (atom != JUI_ATOM_TOMBSTONE && atom_matches(store, atom, text, length)) {
            return slot;
        }
        slot = (slot + 1) & ATOM_SLOT_MASK;
    }
    return JUI_ATOM_SLOT_CAP;
}

uint16_t atom_find(const struct jui_store *store, const char *text, uint32_t length)
{
    uint32_t slot = find_slot(store, text, length);
    return slot == JUI_ATOM_SLOT_CAP ? 0 : store->atoms.slots[slot];
}

static void insert_slot(struct jui_store *store, uint16_t atom, const char *text, uint32_t length)
{
    uint32_t slot = hash_text(text, length) & ATOM_SLOT_MASK;
    while (store->atoms.slots[slot] != 0 && store->atoms.slots[slot] != JUI_ATOM_TOMBSTONE) {
        slot = (slot + 1) & ATOM_SLOT_MASK;
    }
    if (store->atoms.slots[slot] == JUI_ATOM_TOMBSTONE) {
        store->atoms.tombstones--;
    }
    store->atoms.slots[slot] = atom;
}

static void rebuild_slots(struct jui_store *store)
{
    uint16_t atom;
    memset(store->atoms.slots, 0, sizeof store->atoms.slots);
    store->atoms.tombstones = 0;
    for (atom = 1; atom < store->atoms.high_water; atom++) {
        if (store->atoms.references[atom] > 0) {
            uint32_t length;
            const char *text = atom_text(store, atom, &length);
            insert_slot(store, atom, text, length);
        }
    }
}

static uint16_t take_atom_index(struct jui_store *store)
{
    uint16_t atom = store->atoms.free_head;
    if (atom != 0) {
        store->atoms.free_head = (uint16_t)store->atoms.block[atom];
        return atom;
    }
    if (store->atoms.high_water > JUI_ATOM_CAP) {
        return 0;
    }
    return store->atoms.high_water++;
}

static void give_atom_index(struct jui_store *store, uint16_t atom)
{
    store->atoms.block[atom] = store->atoms.free_head;
    store->atoms.free_head = atom;
}

uint16_t atom_intern(struct jui_store *store, const char *text, uint32_t length)
{
    uint16_t atom = atom_find(store, text, length);
    uint32_t block;
    if (atom != 0) {
        store->atoms.references[atom]++;
        return atom;
    }
    if (length > JUI_ATOM_LENGTH_CAP) {
        return 0;
    }
    if ((uint32_t)(store->atoms.live + store->atoms.tombstones + 1) * 4 > JUI_ATOM_SLOT_CAP * 3) {
        rebuild_slots(store);
    }
    atom = take_atom_index(store);
    if (atom == 0) {
        return 0;
    }
    block = allocate_in(store, JUI_ARENA_ATOMS, text, length, JUI_OWNER_ATOM, atom);
    if (block == JUI_NO_BLOCK) {
        give_atom_index(store, atom);
        return 0;
    }
    store->atoms.block[atom] = block;
    store->atoms.references[atom] = 1;
    store->atoms.stamp[atom] = 0;
    store->atoms.live++;
    insert_slot(store, atom, text, length);
    return atom;
}

void atom_retain(struct jui_store *store, uint16_t atom)
{
    if (atom != 0) {
        store->atoms.references[atom]++;
    }
}

void atom_release(struct jui_store *store, uint16_t atom)
{
    uint32_t length;
    const char *text;
    uint32_t slot;
    if (atom == 0 || store->atoms.references[atom] == 0) {
        return;
    }
    store->atoms.references[atom]--;
    if (store->atoms.references[atom] > 0) {
        return;
    }
    text = atom_text(store, atom, &length);
    slot = find_slot(store, text, length);
    if (slot != JUI_ATOM_SLOT_CAP) {
        store->atoms.slots[slot] = JUI_ATOM_TOMBSTONE;
        store->atoms.tombstones++;
    }
    store->atoms.live--;
    give_atom_index(store, atom);
}
