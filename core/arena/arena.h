#ifndef JUI_CORE_ARENA_ARENA_H
#define JUI_CORE_ARENA_ARENA_H

#include <stdbool.h>
#include <stdint.h>

static const uint32_t jui_arena_none = UINT32_MAX;

typedef struct {
    uint8_t *bytes;
    uint32_t *offsets;
    uint32_t capacity;
    uint32_t handle_count;
} JuiArenaStorage;

typedef struct {
    JuiArenaStorage storage;
    uint32_t top;
} JuiArena;

typedef struct {
    uint32_t handle;
    uint32_t length;
} JuiArenaResize;

void jui_arena_init(JuiArena *arena, JuiArenaStorage storage);
__attribute__((warn_unused_result)) uint8_t *jui_arena_reserve(JuiArena *arena, uint32_t handle, uint32_t length);
void jui_arena_drop(JuiArena *arena, uint32_t handle);
void jui_arena_move(JuiArena *arena, uint32_t source, uint32_t target);
__attribute__((warn_unused_result)) const uint8_t *jui_arena_payload(const JuiArena *arena, uint32_t handle);
__attribute__((warn_unused_result)) uint32_t jui_arena_length(const JuiArena *arena, uint32_t handle);
__attribute__((warn_unused_result)) uint32_t jui_arena_used(const JuiArena *arena);
__attribute__((warn_unused_result)) bool jui_arena_fits(const JuiArena *arena, uint32_t new_count, uint32_t new_length,
                                                        JuiArenaResize resize);

#endif
