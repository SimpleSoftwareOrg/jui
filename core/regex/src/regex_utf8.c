#include "core/regex/src/internal.h"

enum {
    lead_two_low = 0xC2,
    lead_two_high = 0xDF,
    lead_three_low = 0xE0,
    lead_three_high = 0xEF,
    lead_four_low = 0xF0,
    lead_four_high = 0xF4,
    lead_surrogate = 0xED,
    second_three_low = 0xA0,
    second_surrogate_high = 0x9F,
    second_four_low = 0x90,
    second_four_high = 0x8F,
    width_two = 2,
    width_three = 3,
    width_four = 4
};

static const uint32_t lead_masks[] = {0x00, 0x7F, 0x1F, 0x0F, 0x07};

static uint32_t sequence_width(uint32_t lead) {
    if (lead < regex_tail_mark) {
        return 1;
    }
    if (lead >= lead_two_low && lead <= lead_two_high) {
        return width_two;
    }
    if (lead >= lead_three_low && lead <= lead_three_high) {
        return width_three;
    }
    if (lead >= lead_four_low && lead <= lead_four_high) {
        return width_four;
    }
    return 0;
}

static bool second_valid(uint32_t lead, uint32_t second) {
    if (lead == lead_three_low) {
        return second >= second_three_low;
    }
    if (lead == lead_surrogate) {
        return second <= second_surrogate_high;
    }
    if (lead == lead_four_low) {
        return second >= second_four_low;
    }
    if (lead == lead_four_high) {
        return second <= second_four_high;
    }
    return true;
}

static bool sequence_valid(const uint8_t *bytes, uint32_t width, uint32_t room) {
    if (width == 0 || width > room) {
        return false;
    }
    for (uint32_t i = 1; i < width; i++) {
        if ((bytes[i] & regex_tail_mask) != regex_tail_mark) {
            return false;
        }
    }
    return width == 1 || second_valid(bytes[0], bytes[1]);
}

bool regex_utf8_valid(JuiBytes text) {
    uint32_t width = 1;
    for (uint32_t offset = 0; offset < text.length; offset += width) {
        width = sequence_width(text.bytes[offset]);
        if (!sequence_valid(text.bytes + offset, width, text.length - offset)) {
            return false;
        }
    }
    return true;
}

uint32_t regex_decode(const uint8_t *bytes, uint32_t length, uint32_t offset, uint32_t *width) {
    if (offset >= length) {
        *width = 0;
        return regex_none;
    }
    uint32_t lead = bytes[offset];
    uint32_t size = sequence_width(lead);
    if (size == 0 || size > length - offset) {
        size = 1;
    }
    uint32_t point = size == 1 ? lead : lead & lead_masks[size];
    for (uint32_t i = 1; i < size; i++) {
        uint32_t tail = bytes[offset + i];
        point = (point << regex_tail_bits) | (tail & regex_tail_value);
    }
    *width = size;
    return point;
}
