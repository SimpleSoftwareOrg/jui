#include <string.h>

#include "input.h"

static char built[1 << 20];
static uint32_t built_used;

void input_start(void) {
    built_used = 0;
    built[0] = 0;
}

const char *input_text(void) {
    return built;
}

uint32_t input_length(void) {
    return built_used;
}

void input_put(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (built_used + length < sizeof built) {
        memcpy(built + built_used, text, length);
        built_used += length;
        built[built_used] = 0;
    }
}

void input_repeat(const char *text, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        input_put(text);
    }
}

void input_number(uint32_t value) {
    char digits[12];
    uint32_t count = 0;
    do {
        digits[10 - count] = "0123456789"[value % 10];
        value /= 10;
        count++;
    } while (value > 0);
    digits[11] = 0;
    input_put(digits + 11 - count);
}

bool capture_has(const Capture *from, const char *needle) {
    uint32_t length = (uint32_t)strlen(needle);
    for (uint32_t i = 0; i + length <= from->json_used; i++) {
        if (memcmp(from->json + i, needle, length) == 0) {
            return true;
        }
    }
    return false;
}
