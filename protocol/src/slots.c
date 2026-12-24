#include <stddef.h>
#include <string.h>

#include "protocol/src/held.h"
#include "protocol/src/internal.h"

enum {
    index_mask = protocol_id_index_slots - 1,
    index_empty = 0,
    index_tombstone = UINT16_MAX,
    load_numerator = 3,
    load_denominator = 4,
    fnv_prime = 16777619
};

static const uint32_t fnv_offset = 2166136261;

void slots_open(ProtocolSlots *slots) {
    slots->renderer_rows = records_cap_component_row;
    memset(slots->index, 0, sizeof slots->index);
    memset(slots->surface, surface_free, sizeof slots->surface);
    memset(slots->defined, 0, sizeof slots->defined);
    slots->free_head = RECORDS_NONE;
    slots->high_water = 0;
    slots->live = 0;
    slots->tombstones = 0;
    slots->fresh = 0;
    arena_open(&slots->arena, slots->arena_bytes, protocol_id_arena_bytes);
}

ProtocolText slot_text(const Protocol *protocol, uint32_t slot) {
    ProtocolText text = {NULL, 0};
    text.bytes = arena_text(&protocol->slots.arena, protocol->slots.block[slot], &text.length);
    return text;
}

uint32_t hash_text(uint32_t hash, const ProtocolText *text) {
    for (uint32_t i = 0; i < text->length; i++) {
        hash = (hash ^ text->bytes[i]) * fnv_prime;
    }
    return hash;
}

static uint32_t hash_key(uint32_t surface, const ProtocolText *text) {
    return hash_text(fnv_offset ^ surface, text) & index_mask;
}

static bool slot_matches(const Protocol *protocol, uint32_t slot, uint32_t surface, const ProtocolText *text) {
    if (protocol->slots.surface[slot] != surface) {
        return false;
    }
    ProtocolText stored = slot_text(protocol, slot);
    return stored.length == text->length && memcmp(stored.bytes, text->bytes, text->length) == 0;
}

static uint32_t find_position(const Protocol *protocol, uint32_t surface, const ProtocolText *text) {
    uint32_t position = hash_key(surface, text);
    for (uint32_t probes = 0; probes < protocol_id_index_slots; probes++) {
        uint32_t entry = protocol->slots.index[position];
        if (entry == index_empty) {
            return RECORDS_NONE;
        }
        if (entry != index_tombstone && slot_matches(protocol, entry - 1, surface, text)) {
            return position;
        }
        position = (position + 1) & index_mask;
    }
    return RECORDS_NONE;
}

uint32_t slot_find(const Protocol *protocol, uint32_t surface, const ProtocolText *text) {
    uint32_t position = find_position(protocol, surface, text);
    uint32_t entry = position == RECORDS_NONE ? index_empty : protocol->slots.index[position];
    return entry == index_empty ? RECORDS_NONE : entry - 1;
}

static void insert_entry(Protocol *protocol, uint32_t slot) {
    ProtocolText text = slot_text(protocol, slot);
    uint32_t position = hash_key(protocol->slots.surface[slot], &text);
    while (protocol->slots.index[position] != index_empty && protocol->slots.index[position] != index_tombstone) {
        position = (position + 1) & index_mask;
    }
    if (protocol->slots.index[position] == index_tombstone) {
        protocol->slots.tombstones--;
    }
    protocol->slots.index[position] = (slot + 1) & UINT16_MAX;
}

static void remove_entry(Protocol *protocol, uint32_t slot) {
    ProtocolText text = slot_text(protocol, slot);
    uint32_t position = find_position(protocol, protocol->slots.surface[slot], &text);
    if (position != RECORDS_NONE) {
        protocol->slots.index[position] = index_tombstone;
        protocol->slots.tombstones++;
    }
}

static void rebuild_index(Protocol *protocol) {
    memset(protocol->slots.index, 0, sizeof protocol->slots.index);
    protocol->slots.tombstones = 0;
    for (uint32_t slot = 0; slot < protocol->slots.high_water; slot++) {
        if (protocol->slots.surface[slot] != surface_free) {
            insert_entry(protocol, slot);
        }
    }
}

static uint32_t take_slot(Protocol *protocol) {
    ProtocolSlots *slots = &protocol->slots;
    uint32_t slot = slots->free_head;
    if (slot != RECORDS_NONE) {
        slots->free_head = slots->block[slot];
        return slot;
    }
    if (slots->high_water >= records_cap_component) {
        return RECORDS_NONE;
    }
    slot = slots->high_water;
    slots->high_water++;
    return slot;
}

static void give_slot(Protocol *protocol, uint32_t slot) {
    held_keep(protocol, slot, 0);
    protocol->slots.surface[slot] = surface_free;
    protocol->slots.defined[slot] = 0;
    protocol->slots.block[slot] = protocol->slots.free_head;
    protocol->slots.free_head = slot;
    protocol->slots.live--;
}

static void fill_slot(Protocol *protocol, uint32_t slot, uint32_t surface, uint32_t block) {
    ProtocolSlots *slots = &protocol->slots;
    slots->surface[slot] = surface & UINT8_MAX;
    slots->block[slot] = block;
    slots->catalog[slot] = 0;
    slots->type[slot] = UINT16_MAX;
    slots->forward[slot] = slot & UINT16_MAX;
    slots->first_edge[slot] = 0;
    slots->edge_count[slot] = 0;
    slots->stamp[slot] = protocol->message.transaction;
    slots->defined_stamp[slot] = 0;
    slots->live++;
    slots->fresh++;
}

static void keep_index_sparse(Protocol *protocol) {
    ProtocolSlots *slots = &protocol->slots;
    if ((slots->live + slots->tombstones + 1) * load_denominator > protocol_id_index_slots * load_numerator) {
        rebuild_index(protocol);
    }
}

static void give_back(ProtocolSlots *slots, uint32_t slot) {
    slots->block[slot] = slots->free_head;
    slots->free_head = slot;
}

uint32_t slot_intern(Protocol *protocol, uint32_t surface, const ProtocolText *text) {
    uint32_t found = slot_find(protocol, surface, text);
    if (found != RECORDS_NONE) {
        return found;
    }
    keep_index_sparse(protocol);
    uint32_t slot = take_slot(protocol);
    if (slot == RECORDS_NONE) {
        return RECORDS_NONE;
    }
    uint32_t block = arena_store(protocol, arena_ids, text, slot);
    if (block == RECORDS_NONE) {
        give_back(&protocol->slots, slot);
        return RECORDS_NONE;
    }
    fill_slot(protocol, slot, surface, block);
    insert_entry(protocol, slot);
    return slot;
}

bool slot_room(const Protocol *protocol) {
    return protocol->slots.free_head != RECORDS_NONE || protocol->slots.high_water < records_cap_component;
}

void slot_release(Protocol *protocol, uint32_t slot) {
    remove_entry(protocol, slot);
    give_slot(protocol, slot);
}

bool slot_owns(const Protocol *protocol, uint32_t owner, uint32_t block) {
    return owner < records_cap_component && protocol->slots.surface[owner] != surface_free && protocol->slots.block[owner] == block;
}

void slot_moved(Protocol *protocol, uint32_t owner, uint32_t block) {
    protocol->slots.block[owner] = block;
}

void slot_rollback(Protocol *protocol) {
    if (protocol->slots.fresh == 0) {
        return;
    }
    for (uint32_t slot = protocol->slots.high_water; slot > 0; slot--) {
        if (protocol->slots.surface[slot - 1] != surface_free && protocol->slots.stamp[slot - 1] == protocol->message.transaction) {
            slot_release(protocol, slot - 1);
        }
    }
    protocol->slots.fresh = 0;
}

void slot_commit(Protocol *protocol) {
    protocol->slots.fresh = 0;
    arena_commit(&protocol->slots.arena);
}

uint32_t slot_final(const Protocol *protocol, uint32_t slot) {
    return slot < records_cap_component ? protocol->slots.forward[slot] : slot;
}

void slot_resolve_pending(Protocol *protocol, uint32_t surface) {
    for (uint32_t slot = 0; slot < protocol->slots.high_water && protocol->slots.fresh > 0; slot++) {
        if (protocol->slots.surface[slot] == surface_pending) {
            ProtocolText text = slot_text(protocol, slot);
            uint32_t found = slot_find(protocol, surface, &text);
            protocol->slots.forward[slot] = (found == RECORDS_NONE ? slot : found) & UINT16_MAX;
        }
    }
}

uint32_t slot_settled(const Protocol *protocol) {
    uint32_t settled = protocol->slots.live;
    for (uint32_t slot = 0; slot < protocol->slots.high_water && protocol->slots.fresh > 0; slot++) {
        bool twice = protocol->slots.surface[slot] == surface_pending && protocol->slots.forward[slot] != slot;
        settled -= twice ? 1 : 0;
    }
    return settled;
}

void slot_apply_pending(Protocol *protocol, uint32_t surface) {
    for (uint32_t slot = 0; slot < protocol->slots.high_water && protocol->slots.fresh > 0; slot++) {
        if (protocol->slots.surface[slot] != surface_pending) {
            continue;
        }
        remove_entry(protocol, slot);
        if (protocol->slots.forward[slot] != slot) {
            give_slot(protocol, slot);
            continue;
        }
        protocol->slots.surface[slot] = surface & UINT8_MAX;
        insert_entry(protocol, slot);
    }
}

void slot_free_surface(Protocol *protocol, uint32_t surface) {
    for (uint32_t slot = protocol->slots.high_water; slot > 0; slot--) {
        if (protocol->slots.surface[slot - 1] == surface) {
            slot_release(protocol, slot - 1);
        }
    }
}
