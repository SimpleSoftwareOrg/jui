#include "core/arena/arena.h"

#include <string.h>

enum {
    word_bytes = sizeof(uint32_t),
    header_bytes = 2 * sizeof(uint32_t),
    align_mask = sizeof(uint32_t) - 1
};

static uint32_t read_word(const uint8_t *where) {
    uint32_t value = 0;
    memcpy(&value, where, word_bytes);
    return value;
}

static void write_word(uint8_t *where, uint32_t value) {
    memcpy(where, &value, word_bytes);
}

static uint32_t block_bytes(uint32_t length) {
    return header_bytes + ((length + align_mask) & ~(uint32_t)align_mask);
}

void jui_arena_init(JuiArena *arena, JuiArenaStorage storage) {
    arena->storage = storage;
    arena->top = 0;
    for (uint32_t handle = 0; handle < storage.handle_count; handle++) {
        storage.offsets[handle] = jui_arena_none;
    }
}

void jui_arena_drop(JuiArena *arena, uint32_t handle) {
    if (handle < arena->storage.handle_count) {
        arena->storage.offsets[handle] = jui_arena_none;
    }
}

static uint32_t move_block(JuiArena *arena, uint32_t offset, uint32_t write) {
    uint8_t *bytes = arena->storage.bytes;
    uint32_t handle = read_word(bytes + offset);
    uint32_t size = block_bytes(read_word(bytes + offset + word_bytes));
    if (handle >= arena->storage.handle_count || arena->storage.offsets[handle] != offset) {
        return write;
    }
    memmove(bytes + write, bytes + offset, size);
    arena->storage.offsets[handle] = write;
    return write + size;
}

static void compact(JuiArena *arena) {
    uint32_t offset = 0;
    uint32_t write = 0;
    while (offset < arena->top) {
        uint32_t size = block_bytes(read_word(arena->storage.bytes + offset + word_bytes));
        write = move_block(arena, offset, write);
        offset += size;
    }
    arena->top = write;
}

uint8_t *jui_arena_reserve(JuiArena *arena, uint32_t handle, uint32_t length) {
    if (handle >= arena->storage.handle_count || length > arena->storage.capacity) {
        return 0;
    }
    jui_arena_drop(arena, handle);
    uint32_t size = block_bytes(length);
    if (size > arena->storage.capacity - arena->top) {
        compact(arena);
    }
    if (size > arena->storage.capacity - arena->top) {
        return 0;
    }
    uint8_t *block = arena->storage.bytes + arena->top;
    write_word(block, handle);
    write_word(block + word_bytes, length);
    arena->storage.offsets[handle] = arena->top;
    arena->top += size;
    return block + header_bytes;
}

const uint8_t *jui_arena_payload(const JuiArena *arena, uint32_t handle) {
    if (handle >= arena->storage.handle_count || arena->storage.offsets[handle] == jui_arena_none) {
        return 0;
    }
    return arena->storage.bytes + arena->storage.offsets[handle] + header_bytes;
}

uint32_t jui_arena_length(const JuiArena *arena, uint32_t handle) {
    if (handle >= arena->storage.handle_count || arena->storage.offsets[handle] == jui_arena_none) {
        return 0;
    }
    return read_word(arena->storage.bytes + arena->storage.offsets[handle] + word_bytes);
}

uint32_t jui_arena_used(const JuiArena *arena) {
    return arena->top;
}

static uint32_t live_bytes(const JuiArena *arena, uint32_t skip) {
    uint32_t live = 0;
    for (uint32_t handle = 0; handle < arena->storage.handle_count; handle++) {
        if (handle != skip && arena->storage.offsets[handle] != jui_arena_none) {
            live += block_bytes(read_word(arena->storage.bytes + arena->storage.offsets[handle] + word_bytes));
        }
    }
    return live;
}

bool jui_arena_fits(const JuiArena *arena, uint32_t new_count, uint32_t new_length, JuiArenaResize resize) {
    uint32_t capacity = arena->storage.capacity;
    uint32_t used = live_bytes(arena, resize.handle);
    if (used > capacity) {
        return false;
    }
    uint32_t remaining = capacity - used;
    if (resize.handle != jui_arena_none) {
        if (resize.length > capacity || block_bytes(resize.length) > remaining) {
            return false;
        }
        remaining -= block_bytes(resize.length);
    }
    if (new_count == 0) {
        return true;
    }
    return new_length <= capacity && new_count <= remaining / block_bytes(new_length);
}

void jui_arena_move(JuiArena *arena, uint32_t source, uint32_t target) {
    uint32_t count = arena->storage.handle_count;
    if (source >= count || target >= count || source == target) {
        return;
    }
    uint32_t offset = arena->storage.offsets[source];
    arena->storage.offsets[target] = offset;
    arena->storage.offsets[source] = jui_arena_none;
    if (offset != jui_arena_none) {
        write_word(arena->storage.bytes + offset, target);
    }
}
