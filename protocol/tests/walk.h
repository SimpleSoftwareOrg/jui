#ifndef JUI_PROTOCOL_TESTS_WALK_H
#define JUI_PROTOCOL_TESTS_WALK_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t records;
    uint32_t programs;
    uint32_t children;
    uint64_t digest;
} WalkCounts;

bool walk_program(const uint8_t *program, uint32_t length, bool constant_only, WalkCounts *counts);
bool walk_records(const uint8_t *bytes, uint32_t size, WalkCounts *counts);

#endif
