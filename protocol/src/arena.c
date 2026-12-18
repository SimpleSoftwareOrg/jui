#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { block_header = 8, owner_offset = 4 };

void arena_open(ProtocolArena *arena, uint8_t *bytes, uint32_t capacity) {
    arena->bytes = bytes;
    arena->capacity = capacity;
    arena->used = 0;
    arena->mark = 0;
}

uint32_t arena_room(const ProtocolArena *arena) {
    return arena->capacity - arena->used;
}

uint32_t arena_block_bytes(uint32_t length) {
    return block_header + length;
}

uint32_t arena_put(ProtocolArena *arena, const uint8_t *text, uint32_t length, uint32_t owner) {
    if (length > arena->capacity || arena_block_bytes(length) > arena_room(arena)) {
        return RECORDS_NONE;
    }
    uint32_t block = arena->used + block_header;
    uint8_t *header = arena->bytes + arena->used;
    memcpy(header, &length, sizeof length);
    memcpy(header + owner_offset, &owner, sizeof owner);
    if (length > 0) {
        memcpy(header + block_header, text, length);
    }
    arena->used += arena_block_bytes(length);
    return block;
}

const uint8_t *arena_text(const ProtocolArena *arena, uint32_t block, uint32_t *length) {
    *length = 0;
    if (block == RECORDS_NONE || block < block_header) {
        return arena->bytes;
    }
    memcpy(length, arena->bytes + block - block_header, sizeof *length);
    return arena->bytes + block;
}

void arena_set_owner(ProtocolArena *arena, uint32_t block, uint32_t owner) {
    memcpy(arena->bytes + block - owner_offset, &owner, sizeof owner);
}

void arena_commit(ProtocolArena *arena) {
    arena->mark = arena->used;
}

void arena_rollback(ProtocolArena *arena) {
    arena->used = arena->mark;
}

uint32_t arena_next(const ProtocolArena *arena, uint32_t block, uint32_t *owner) {
    uint32_t length = 0;
    memcpy(&length, arena->bytes + block - block_header, sizeof length);
    memcpy(owner, arena->bytes + block - owner_offset, sizeof *owner);
    return block + length + block_header;
}

uint32_t arena_first(void) {
    return block_header;
}

uint32_t arena_move(ProtocolArena *arena, uint32_t block, uint32_t write) {
    uint32_t length = 0;
    memcpy(&length, arena->bytes + block - block_header, sizeof length);
    memmove(arena->bytes + write, arena->bytes + block - block_header, arena_block_bytes(length));
    return write + block_header;
}

static ProtocolArena *arena_of(Protocol *protocol, uint32_t which) {
    return which == arena_ids ? &protocol->slots.arena : &protocol->data.arena;
}

static bool owns(const Protocol *protocol, uint32_t which, uint32_t owner, uint32_t block) {
    return which == arena_ids ? slot_owns(protocol, owner, block) : node_owns(protocol, owner, block);
}

static void moved(Protocol *protocol, uint32_t which, uint32_t owner, uint32_t block) {
    if (which == arena_ids) {
        slot_moved(protocol, owner, block);
    } else {
        node_moved(protocol, owner, block);
    }
}

void arena_compact(Protocol *protocol, uint32_t which) {
    ProtocolArena *arena = arena_of(protocol, which);
    uint32_t write = 0;
    uint32_t mark = arena->mark;
    for (uint32_t block = block_header; block - block_header < arena->used;) {
        uint32_t owner = 0;
        uint32_t next = arena_next(arena, block, &owner);
        if (block - block_header == arena->mark) {
            mark = write;
        }
        if (owns(protocol, which, owner, block)) {
            uint32_t placed = arena_move(arena, block, write);
            moved(protocol, which, owner, placed);
            write = placed + (next - block) - block_header;
        }
        block = next;
    }
    arena->mark = arena->mark >= arena->used ? write : mark;
    arena->used = write;
}

uint32_t arena_store(Protocol *protocol, uint32_t which, const ProtocolText *text, uint32_t owner) {
    ProtocolArena *arena = arena_of(protocol, which);
    if (arena_block_bytes(text->length) > arena_room(arena)) {
        arena_compact(protocol, which);
    }
    return arena_put(arena, text->bytes, text->length, owner);
}
