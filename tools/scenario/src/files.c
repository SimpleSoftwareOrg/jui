#include <stdlib.h>

#include "runner.h"

enum {
    decimal = 10,
    word_bits = 32
};

static const char digit_characters[] = "0123456789";

static uint32_t digit_of(char character) {
    for (uint32_t digit = 0; digit < decimal; digit++) {
        if (digit_characters[digit] == character) {
            return digit;
        }
    }
    return decimal;
}

uint32_t runner_number(const char *text) {
    uint32_t value = 0;
    for (const char *next = text; digit_of(*next) < decimal && value < UINT16_MAX; next++) {
        value = value * decimal + digit_of(*next);
    }
    return value;
}

static uint32_t narrow(size_t value) {
    uint32_t result = 0;
    for (uint32_t bit = 0; bit < word_bits; bit++) {
        result |= (value >> bit & 1) != 0 ? 1u << bit : 0;
    }
    return value <= UINT32_MAX ? result : 0;
}

uint32_t runner_band_rows(const char *setting, uint32_t width) {
    const char *wanted = getenv(setting);
    uint32_t most = band_pixels / width;
    uint32_t rows = wanted != NULL ? runner_number(wanted) : most;
    return rows > 0 && rows < most ? rows : most;
}

uint32_t runner_load(const char *path, uint8_t *bytes, uint32_t capacity) {
    FILE *file = fopen(path, "rb");
    if (file == 0) {
        return 0;
    }
    size_t length = fread(bytes, 1, capacity, file);
    bool whole = feof(file) != 0;
    return fclose(file) == 0 && whole ? narrow(length) : 0;
}
