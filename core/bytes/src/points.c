#include "core/bytes/bytes.h"

enum {
    tail_mask = 0xC0,
    tail_mark = 0x80
};

static bool starts(uint8_t byte) {
    return (byte & tail_mask) != tail_mark;
}

uint32_t jui_bytes_points(JuiBytes text) {
    uint32_t points = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        points += starts(text.bytes[i]) ? 1 : 0;
    }
    return points;
}

uint32_t jui_bytes_points_before(JuiBytes text, uint32_t end) {
    JuiBytes head = {text.bytes, end < text.length ? end : text.length};
    return jui_bytes_points(head);
}

uint32_t jui_bytes_point_at(JuiBytes text, uint32_t index) {
    uint32_t points = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        points += starts(text.bytes[i]) ? 1 : 0;
        if (points > index) {
            return i;
        }
    }
    return text.length;
}
