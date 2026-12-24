#include "protocol/src/internal.h"

enum {
    xid_ascii_limit = 0x80,
    xid_tail_bits = 0x3F,
    xid_shift = 6,
    xid_sequence_cap = 4,
    xid_start_bit = 1,
    xid_more = 0x80,
    xid_group_mask = 0x7F,
    xid_group_bits = 7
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

static uint32_t next_step(uint32_t *place) {
    uint32_t value = 0;
    uint32_t shift = 0;
    uint8_t group = xid_more;
    for (; (group & xid_more) != 0; shift += xid_group_bits) {
        group = xid_steps[*place];
        value |= (uint32_t)(group & xid_group_mask) << shift;
        (*place)++;
    }
    return value;
}

static uint32_t table_class(uint32_t point) {
    uint32_t next = xid_ascii_limit;
    for (uint32_t place = 0; place < xid_size;) {
        uint32_t step = next_step(&place);
        uint32_t first = next + (step >> 1);
        next = first + next_step(&place) + 1;
        if (point < next) {
            bool starts = (step & xid_start_bit) != 0;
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

uint32_t xid_class(const uint8_t *bytes, uint32_t length, uint32_t *size) {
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
