#include "internal.h"

enum {
    case_bit = 0x20
};

bool eval_letter(uint8_t byte) {
    uint8_t lower = byte | case_bit;
    return lower >= 'a' && lower <= 'z';
}

bool eval_alphanumeric(uint8_t byte) {
    return eval_letter(byte) || (byte >= '0' && byte <= '9');
}

bool eval_same_folded_raw(const uint8_t *bytes, uint32_t length, const char *word) {
    JuiBytes lower = jui_bytes_of(word);
    bool same = length == lower.length;
    for (uint32_t i = 0; same && i < length; i++) {
        same = (bytes[i] | case_bit) == lower.bytes[i];
    }
    return same;
}

uint32_t eval_folded_among(JuiBytes text, const char *words, uint32_t width, uint32_t count) {
    uint32_t place = 0;
    while (place < count && !eval_same_folded(text, words + place * width)) {
        place++;
    }
    return place;
}
