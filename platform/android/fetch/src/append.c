#include "platform/android/fetch/src/append.h"

#include <string.h>

enum append_constants { decimal_base = 10, number_digits = 10 };

bool fetch_append(struct fetch_buffer *out, const uint8_t *bytes, uint32_t length) {
    if (out->capacity - out->used < length) {
        return false;
    }
    if (length > 0) {
        memcpy(out->bytes + out->used, bytes, length);
    }
    out->used += length;
    return true;
}

bool fetch_append_text(struct fetch_buffer *out, const char *text) {
    return fetch_append(out, (const uint8_t *)text, (uint32_t)strlen(text));
}

bool fetch_append_number(struct fetch_buffer *out, uint32_t value) {
    uint8_t digits[number_digits];
    uint32_t count = 0;
    do {
        digits[number_digits - 1 - count] = (uint8_t)((uint8_t)'0' + value % decimal_base);
        value /= decimal_base;
        count++;
    } while (value > 0 && count < number_digits);
    return fetch_append(out, digits + number_digits - count, count);
}
