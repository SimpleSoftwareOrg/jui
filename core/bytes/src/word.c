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
