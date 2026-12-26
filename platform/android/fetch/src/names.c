#include <string.h>

#include "platform/android/fetch/fetch.h"

enum names_constants { nibble_bits = 4, nibble_mask = 0x0F, nibble_invalid = 16, digit_values = 10, digits_per_byte = 2 };

static uint32_t nibble_of(uint8_t byte) {
    if (byte >= (uint8_t)'0' && byte <= (uint8_t)'9') {
        return (uint32_t)(byte - (uint8_t)'0');
    }
    if (byte >= (uint8_t)'a' && byte <= (uint8_t)'f') {
        return (uint32_t)(byte - (uint8_t)'a') + digit_values;
    }
    return nibble_invalid;
}

static bool digits_match(const uint8_t *digest, const char *hex, size_t count) {
    for (size_t index = 0; index < count; index++) {
        uint32_t shift = index % digits_per_byte == 0 ? nibble_bits : 0;
        uint32_t expected = (uint32_t)digest[index / digits_per_byte] >> shift & nibble_mask;
        if (nibble_of((uint8_t)hex[index]) != expected) {
            return false;
        }
    }
    return true;
}

bool fetch_digest_is(const uint8_t *digest, const char *hex) {
    size_t count = strlen(hex);
    return count > 0 && count <= fetch_hex_digits && digits_match(digest, hex, count);
}

static const char *last_dot(const char *name) {
    const char *found = NULL;
    for (; *name != 0; name++) {
        found = *name == '.' ? name : found;
    }
    return found;
}

bool fetch_name_matches(const char *name, const uint8_t *digest) {
    const char *dot = last_dot(name);
    if (dot == NULL || (size_t)(dot - name) < fetch_suffix_digits + 1) {
        return false;
    }
    const char *suffix = dot - fetch_suffix_digits;
    return suffix[-1] == '-' && digits_match(digest, suffix, fetch_suffix_digits);
}
