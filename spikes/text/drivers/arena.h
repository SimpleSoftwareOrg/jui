#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
struct jui_arena_report {
    size_t live_bytes;
    size_t peak_live_bytes;
    size_t high_water_bytes;
    size_t allocation_count;
    size_t setup_live_bytes;
    size_t failed_allocations;
};
void jui_arena_reset(unsigned char *memory, size_t capacity);
void *jui_arena_allocate(size_t size);
void *jui_arena_allocate_zeroed(size_t count, size_t size);
void *jui_arena_reallocate(void *pointer, size_t size);
void jui_arena_free(void *pointer);
void jui_arena_mark_setup(void);
struct jui_arena_report jui_arena_read_report(void);
#ifdef __cplusplus
}
#endif
