#include "arena.h"
#include <string.h>

enum { arena_alignment = 16 };

struct arena_header {
    unsigned size;
    unsigned previous_top;
    unsigned freed;
    unsigned padding;
};

static unsigned char *arena_base;
static size_t arena_capacity;
static size_t arena_top;
static struct jui_arena_report arena_report;

static size_t round_to_alignment(size_t size)
{
    return (size + arena_alignment - 1) & ~(size_t)(arena_alignment - 1);
}

static struct arena_header *header_of(void *pointer)
{
    return (struct arena_header *)((unsigned char *)pointer - sizeof(struct arena_header));
}

static size_t block_end(struct arena_header *header)
{
    size_t start = (size_t)((unsigned char *)header - arena_base);
    return start + sizeof(struct arena_header) + round_to_alignment(header->size);
}

static struct arena_header *top_header(void)
{
    struct arena_header *candidate = 0;
    size_t offset = 0;
    while (offset < arena_top) {
        candidate = (struct arena_header *)(arena_base + offset);
        offset = block_end(candidate);
    }
    return candidate;
}

static void pop_freed_blocks(void)
{
    struct arena_header *header = top_header();
    while (header && header->freed) {
        arena_top = header->previous_top;
        header = top_header();
    }
}

void jui_arena_reset(unsigned char *memory, size_t capacity)
{
    struct jui_arena_report empty_report = { 0, 0, 0, 0, 0, 0 };
    arena_base = memory;
    arena_capacity = capacity;
    arena_top = 0;
    arena_report = empty_report;
}

static void record_allocation(size_t size)
{
    arena_report.live_bytes += size;
    arena_report.allocation_count += 1;
    if (arena_report.live_bytes > arena_report.peak_live_bytes) {
        arena_report.peak_live_bytes = arena_report.live_bytes;
    }
    if (arena_top > arena_report.high_water_bytes) {
        arena_report.high_water_bytes = arena_top;
    }
}

void *jui_arena_allocate(size_t size)
{
    size_t needed = sizeof(struct arena_header) + round_to_alignment(size);
    struct arena_header *header;
    if (arena_top + needed > arena_capacity) {
        arena_report.failed_allocations += 1;
        return 0;
    }
    header = (struct arena_header *)(arena_base + arena_top);
    header->size = (unsigned)size;
    header->previous_top = (unsigned)arena_top;
    header->freed = 0;
    arena_top += needed;
    record_allocation(size);
    return header + 1;
}

void *jui_arena_allocate_zeroed(size_t count, size_t size)
{
    void *pointer = jui_arena_allocate(count * size);
    if (pointer) {
        memset(pointer, 0, count * size);
    }
    return pointer;
}

void jui_arena_free(void *pointer)
{
    struct arena_header *header;
    if (!pointer) {
        return;
    }
    header = header_of(pointer);
    header->freed = 1;
    arena_report.live_bytes -= header->size;
    pop_freed_blocks();
}

static void *grow_top_block(struct arena_header *header, size_t size)
{
    size_t start = (size_t)((unsigned char *)header - arena_base);
    size_t needed = sizeof(struct arena_header) + round_to_alignment(size);
    if (start + needed > arena_capacity) {
        arena_report.failed_allocations += 1;
        return 0;
    }
    arena_report.live_bytes -= header->size;
    header->size = (unsigned)size;
    arena_top = start + needed;
    arena_report.allocation_count -= 1;
    record_allocation(size);
    return header + 1;
}

void *jui_arena_reallocate(void *pointer, size_t size)
{
    struct arena_header *header;
    void *moved;
    if (!pointer) {
        return jui_arena_allocate(size);
    }
    header = header_of(pointer);
    if (block_end(header) == arena_top) {
        return grow_top_block(header, size);
    }
    moved = jui_arena_allocate(size);
    if (moved) {
        memcpy(moved, pointer, header->size < size ? header->size : size);
        jui_arena_free(pointer);
    }
    return moved;
}

void jui_arena_mark_setup(void)
{
    arena_report.setup_live_bytes = arena_report.live_bytes;
}

struct jui_arena_report jui_arena_read_report(void)
{
    return arena_report;
}
