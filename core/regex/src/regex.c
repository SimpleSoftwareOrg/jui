#include "core/regex/src/internal.h"

static RegexSpace space;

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

static bool utf8_valid(JuiBytes text) {
    uint32_t width = 1;
    for (uint32_t offset = 0; offset < text.length; offset += width) {
        width = sequence_width(text.bytes[offset]);
        if (!sequence_valid(text.bytes + offset, width, text.length - offset)) {
            return false;
        }
    }
    return true;
}

static uint32_t lead_count(JuiBytes text) {
    uint32_t count = 0;
    for (uint32_t offset = 0; offset < text.length; offset++) {
        count += (text.bytes[offset] & regex_tail_mask) != regex_tail_mark ? 1u : 0u;
    }
    return count;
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

uint32_t regex_peek(const RegexScanner *scanner) {
    uint32_t width = 0;
    return regex_decode(scanner->bytes, scanner->length, scanner->offset, &width);
}

uint32_t regex_peek_second(const RegexScanner *scanner) {
    uint32_t width = 0;
    uint32_t point = regex_decode(scanner->bytes, scanner->length, scanner->offset, &width);
    if (point == regex_none) {
        return regex_none;
    }
    return regex_decode(scanner->bytes, scanner->length, scanner->offset + width, &width);
}

uint32_t regex_next(RegexScanner *scanner) {
    uint32_t width = 0;
    uint32_t point = regex_decode(scanner->bytes, scanner->length, scanner->offset, &width);
    if (point == regex_none) {
        scanner->failed = true;
    }
    scanner->offset += width;
    return point;
}

void regex_skip(RegexScanner *scanner) {
    uint32_t width = 0;
    uint32_t point = regex_decode(scanner->bytes, scanner->length, scanner->offset, &width);
    scanner->failed = scanner->failed || point == regex_none;
    scanner->offset += width;
}

bool regex_eat(RegexScanner *scanner, uint32_t point) {
    if (regex_peek(scanner) != point) {
        return false;
    }
    regex_skip(scanner);
    return true;
}

JuiRegexVerdict jui_regex_test(JuiBytes pattern, JuiBytes value) {
    if (lead_count(pattern) > regex_pattern_cap) {
        return jui_regex_too_long;
    }
    if (!utf8_valid(pattern) || !regex_parse(&space, pattern)) {
        return jui_regex_unsupported;
    }
    JuiRegexVerdict verdict = regex_check(&space);
    if (verdict != jui_regex_found) {
        return verdict;
    }
    uint32_t length = lead_count(value);
    if (length > regex_value_cap || !utf8_valid(value)) {
        return jui_regex_missing;
    }
    return regex_run(&space, value, length) ? jui_regex_found : jui_regex_missing;
}
