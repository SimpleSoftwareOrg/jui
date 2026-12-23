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

bool eval_same_folded(JuiBytes text, const char *word) {
    JuiBytes lower = jui_bytes_of(word);
    bool same = text.length == lower.length;
    for (uint32_t i = 0; same && i < text.length; i++) {
        same = (text.bytes[i] | case_bit) == lower.bytes[i];
    }
    return same;
}
