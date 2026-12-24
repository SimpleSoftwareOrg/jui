#include "core/bytes/bytes.h"

JuiBytes jui_bytes_of(const char *word) {
    JuiBytes bytes = {(const uint8_t *)word, 0};
    while (word[bytes.length] != 0) {
        bytes.length++;
    }
    return bytes;
}

bool jui_bytes_is(JuiBytes text, const char *word) {
    uint32_t same = 0;
    while (same < text.length && word[same] != 0 && text.bytes[same] == (uint8_t)word[same]) {
        same++;
    }
    return same == text.length && word[same] == 0;
}

uint32_t jui_bytes_among(JuiBytes text, const char *const *words, uint32_t count) {
    uint32_t place = 0;
    while (place < count && !jui_bytes_is(text, words[place])) {
        place++;
    }
    return place;
}
