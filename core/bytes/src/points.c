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

static Place walked(const uint8_t *bytes, uint32_t length, uint32_t most) {
    Place place = {0, 0};
    while (length - place.byte >= word_bytes) {
        uint32_t found = word_starts(bytes + place.byte);
        if (place.points + found > most) {
            break;
        }
        place.points += found;
        place.byte += word_bytes;
    }
    while (place.byte < length) {
        uint32_t found = starts(bytes[place.byte], 1);
        if (place.points + found > most) {
            break;
        }
        place.points += found;
        place.byte++;
    }
    return place;
}

uint32_t jui_bytes_points_raw(const uint8_t *bytes, uint32_t length) {
    return walked(bytes, length, length).points;
}

__attribute__((minsize)) uint32_t jui_bytes_points_before_raw(const uint8_t *bytes, uint32_t length, uint32_t end) {
    return jui_bytes_points_raw(bytes, end < length ? end : length);
}

uint32_t jui_bytes_point_at_raw(const uint8_t *bytes, uint32_t length, uint32_t index) {
    return walked(bytes, length, index).byte;
}
