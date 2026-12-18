#include "bounds.h"

#include "core.h"

enum {
    side_slot_bytes = 16384,
    side_alignment = 16
};

static _Alignas(side_alignment) uint8_t side_arena[core_slot_cap][side_slot_bytes];

uintptr_t core_side_base(uint32_t slot) {
    return slot < core_slot_cap ? (uintptr_t)side_arena[slot] : 0;
}

uint32_t core_side_bytes(void) {
    return side_slot_bytes;
}

uint32_t bounds_package(uint32_t slot, uintptr_t address, uint32_t length) {
    if (slot >= core_slot_cap) {
        return 0;
    }
    uintptr_t first = (uintptr_t)side_arena[slot];
    return address >= first && address <= first + side_slot_bytes && length <= first + side_slot_bytes - address;
}

uint32_t bounds_function(uint32_t slot, uintptr_t function) {
    return slot < core_slot_cap && function != 0;
}
