#include "core/bytes/bytes.h"

enum {
    word_bytes = sizeof(uint64_t),
    top_bit = 7,
    next_bit = 6
};

static const uint64_t each_byte = 0x0101010101010101ULL;

typedef struct {
    uint32_t byte;
    uint32_t points;
} Place;

static uint32_t starts(uint64_t bytes, uint64_t each) {
    int found = __builtin_popcountll((~bytes >> top_bit | bytes >> next_bit) & each);
    return (uint32_t)found;
}

static uint32_t word_starts(const uint8_t *bytes) {
    uint64_t word = 0;
    __builtin_memcpy(&word, bytes, sizeof word);
    return starts(word, each_byte);
}

static Place walked(JuiBytes text, uint32_t most) {
    Place place = {0, 0};
    while (text.length - place.byte >= word_bytes) {
        uint32_t found = word_starts(text.bytes + place.byte);
        if (place.points + found > most) {
            break;
        }
        place.points += found;
        place.byte += word_bytes;
    }
    while (place.byte < text.length) {
        uint32_t found = starts(text.bytes[place.byte], 1);
        if (place.points + found > most) {
            break;
        }
        place.points += found;
        place.byte++;
    }
    return place;
}

uint32_t jui_bytes_points(JuiBytes text) {
    return walked(text, text.length).points;
}

uint32_t jui_bytes_points_before(JuiBytes text, uint32_t end) {
    JuiBytes head = {text.bytes, end < text.length ? end : text.length};
    return jui_bytes_points(head);
}

uint32_t jui_bytes_point_at(JuiBytes text, uint32_t index) {
    return walked(text, index).byte;
}
