#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "records/records.h"
#include "walk.h"

static uint64_t aligned_copy[records_cap_record_bytes / sizeof(uint64_t)];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    WalkCounts counts = {0, 0, 0, 0};
    uint32_t length = size > sizeof aligned_copy ? (uint32_t)sizeof aligned_copy : (uint32_t)size;
    const uint8_t *bytes = data;
    if ((uintptr_t)data % 8 != 0) {
        memcpy(aligned_copy, data, length);
        bytes = (const uint8_t *)aligned_copy;
    }
    bool inside = length > 0 && bytes[0] >= 0xFEu ? walk_program(bytes + 1, length - 1, bytes[0] == 0xFFu, &counts)
                                                   : walk_records(bytes, length, &counts);
    if (!inside) {
        __builtin_trap();
    }
    return 0;
}
