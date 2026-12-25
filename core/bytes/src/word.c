#include "core/bytes/bytes.h"

JuiBytes jui_bytes_of(const char *word) {
    JuiBytes bytes = {(const uint8_t *)word, 0};
    while (word[bytes.length] != 0) {
        bytes.length++;
    }
    return bytes;
}

bool jui_bytes_is_raw(const uint8_t *bytes, uint32_t length, const char *word) {
    uint32_t same = 0;
    while (same < length && word[same] != 0 && bytes[same] == (uint8_t)word[same]) {
        same++;
    }
    return same == length && word[same] == 0;
}

uint32_t jui_bytes_among_raw(const uint8_t *bytes, uint32_t length, const char *const *words, uint32_t count) {
    uint32_t place = 0;
    while (place < count && !jui_bytes_is_raw(bytes, length, words[place])) {
        place++;
    }
    return place;
}
