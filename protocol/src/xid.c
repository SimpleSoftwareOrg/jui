#include "protocol/src/internal.h"

enum {
    xid_ascii_limit = 0x80,
    xid_tail_bits = 0x3F,
    xid_shift = 6,
    xid_sequence_cap = 4,
    xid_byte_bits = 8,
    xid_pair_count = 2
};

static const uint8_t lead_floor[xid_sequence_cap] = {0, 0xC0, 0xE0, 0xF0};
static const uint8_t lead_bits[xid_sequence_cap] = {0, 0x1F, 0x0F, 0x07};

static uint32_t sequence_size(uint8_t lead) {
    uint32_t size = 1;
    for (uint32_t count = 1; count < xid_sequence_cap; count++) {
        size = lead >= lead_floor[count] ? count + 1 : size;
    }
    return size;
}

static uint32_t decode(const uint8_t *bytes, uint32_t length, uint32_t *point) {
    uint32_t size = sequence_size(bytes[0]);
    if (bytes[0] < xid_ascii_limit || size > length) {
        *point = bytes[0];
        return 1;
    }
    uint32_t code = bytes[0] & lead_bits[size - 1];
    for (uint32_t i = 1; i < size; i++) {
        code = (code << xid_shift) | (bytes[i] & xid_tail_bits);
    }
    *point = code;
    return size;
}

static uint32_t next_bit(uint32_t *bit) {
    uint32_t value = (xid_steps[*bit / xid_byte_bits] >> (*bit % xid_byte_bits)) & 1u;
    (*bit)++;
    return value;
}

static uint32_t next_golomb(uint32_t *bit, uint32_t order) {
    uint32_t width = 0;
    while (next_bit(bit) == 0) {
        width++;
    }
    uint32_t value = 0;
    for (uint32_t i = 0; i < width + order; i++) {
        value = (value << 1) | next_bit(bit);
    }
    return (((1u << width) - 1u) << order) + value;
}

__attribute__((minsize)) static uint32_t table_class(uint32_t point) {
    uint32_t next = xid_ascii_limit;
    uint32_t bit = 0;
    for (uint32_t run = 0; run < xid_runs; run++) {
        bool starts = next_bit(&bit) != 0;
        uint32_t pair[xid_pair_count];
        for (uint32_t i = 0; i < xid_pair_count; i++) {
            pair[i] = next_golomb(&bit, i + 1u);
        }
        uint32_t first = next + pair[0];
        next = first + pair[1] + 1u;
        if (point < next) {
            return point < first ? xid_none : starts ? xid_start : xid_continue;
        }
    }
    return xid_none;
}

static uint32_t ascii_class(uint32_t point) {
    bool letter = (point >= 'a' && point <= 'z') || (point >= 'A' && point <= 'Z') || point == '_';
    if (letter) {
        return xid_start;
    }
    return point >= '0' && point <= '9' ? xid_continue : xid_none;
}

__attribute__((minsize)) uint32_t xid_class(const uint8_t *bytes, uint32_t length, uint32_t *size) {
    uint32_t point = 0;
    if (length == 0) {
        *size = 0;
        return xid_none;
    }
    *size = decode(bytes, length, &point);
    return point < xid_ascii_limit ? ascii_class(point) : table_class(point);
}

bool xid_identifier(const uint8_t *bytes, uint32_t length) {
    uint32_t size = 0;
    uint32_t place = 0;
    if (xid_class(bytes, length, &size) != xid_start) {
        return false;
    }
    for (place = size; place < length; place += size) {
        if (xid_class(bytes + place, length - place, &size) == xid_none) {
            return false;
        }
    }
    return true;
}
