#include <string.h>

#include "core/src/internal.h"

enum {
    word_bits = 32
};

uint32_t core_low_word(uint64_t value) {
    uint32_t word = 0;
    for (uint32_t bit = 0; bit < word_bits; bit++) {
        word |= (value >> bit & 1) != 0 ? 1u << bit : 0;
    }
    return word;
}

uint32_t core_address(const void *pointer) {
    uintptr_t value = 0;
    memcpy(&value, &pointer, sizeof value);
    return value <= UINT32_MAX ? core_low_word(value) : 0;
}
