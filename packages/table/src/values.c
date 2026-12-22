#include "parts.h"

enum {
    decimal_base = 10,
    key_bytes = 7,
    bits_per_byte = 8,
    digits_cap = 18,
    fold_distance = 32,
    cyrillic_ext_distance = 80,
    utf8_max_bytes = 4,
    utf8_two_bytes = 2,
    utf8_three_bytes = 3,
    utf8_shift = 6,
    utf8_shift_three = 12,
    utf8_shift_four = 18,
    utf8_cont_mask = 0xC0u,
    utf8_cont_tag = 0x80u,
    utf8_cont_bits = 0x3Fu,
    utf8_lead_two = 0xC0u,
    utf8_lead_three = 0xE0u,
    utf8_lead_four = 0xF0u,
    utf8_mask_two = 0x1Fu,
    utf8_mask_three = 0x0Fu,
    utf8_mask_four = 0x07u,
    utf8_mask_ascii = 0x7Fu,
    utf8_check_four = 0xF8u,
    utf8_limit_one = 0x80u,
    utf8_limit_two = 0x800u,
    utf8_limit_three = 0x10000u,
    latin_upper_first = 0x00C0u,
    latin_upper_last = 0x00DEu,
    latin_multiply = 0x00D7u,
    latin_end = 0x0100u,
    greek_block_first = 0x0370u,
    greek_block_last = 0x03FFu,
    greek_archaic_first = 0x0370u,
    greek_archaic_last = 0x0373u,
    greek_pamphylian = 0x0376u,
    greek_yot_upper = 0x037Fu,
    greek_yot_lower = 0x03F3u,
    greek_alpha_tonos = 0x0386u,
    greek_alpha_tonos_lower = 0x03ACu,
    greek_eps_iota_first = 0x0388u,
    greek_eps_iota_last = 0x038Au,
    greek_eps_iota_shift = 0x25u,
    greek_omicron_tonos = 0x038Cu,
    greek_omicron_tonos_lower = 0x03CCu,
    greek_ups_omega_first = 0x038Eu,
    greek_ups_omega_last = 0x038Fu,
    greek_ups_omega_shift = 0x3Fu,
    greek_upper_first = 0x0391u,
    greek_upper_last = 0x03ABu,
    greek_reserved = 0x03A2u,
    greek_final_sigma = 0x03C2u,
    greek_sigma = 0x03C3u,
    greek_kai_upper = 0x03CFu,
    greek_kai_lower = 0x03D7u,
    greek_coptic_first = 0x03D8u,
    greek_coptic_last = 0x03EFu,
    greek_sho_upper = 0x03F7u,
    greek_sho_lower = 0x03F8u,
    greek_san_upper = 0x03FAu,
    greek_san_lower = 0x03FBu,
    greek_theta_symbol = 0x03F4u,
    greek_theta_lower = 0x03B8u,
    greek_lunate_upper = 0x03F9u,
    greek_lunate_lower = 0x03F2u,
    greek_reversed_first = 0x03FDu,
    greek_reversed_last = 0x03FFu,
    greek_reversed_shift = 0x82u,
    cyrillic_block_first = 0x0400u,
    cyrillic_block_last = 0x04FFu,
    cyrillic_ext_first = 0x0400u,
    cyrillic_ext_last = 0x040Fu,
    cyrillic_upper_first = 0x0410u,
    cyrillic_upper_last = 0x042Fu,
    cyrillic_pair_a_first = 0x0460u,
    cyrillic_pair_a_last = 0x0481u,
    cyrillic_pair_b_first = 0x048Au,
    cyrillic_pair_b_last = 0x04BFu,
    cyrillic_palochka = 0x04C0u,
    cyrillic_palochka_lower = 0x04CFu,
    cyrillic_odd_first = 0x04C1u,
    cyrillic_odd_last = 0x04CEu,
    cyrillic_pair_c_first = 0x04D0u,
    cyrillic_pair_c_last = 0x04FFu
};

static uint32_t fold_even_pair(uint32_t code) {
    return (code & 1u) == 0 ? code + 1 : code;
}

static uint32_t fold_latin(uint32_t code) {
    if (code >= 'A' && code <= 'Z') {
        return code + fold_distance;
    }
    if (code >= latin_upper_first && code <= latin_upper_last && code != latin_multiply) {
        return code + fold_distance;
    }
    return code;
}

static uint32_t fold_greek_accent(uint32_t code) {
    if (code == greek_alpha_tonos) {
        return greek_alpha_tonos_lower;
    }
    if (code >= greek_eps_iota_first && code <= greek_eps_iota_last) {
        return code + greek_eps_iota_shift;
    }
    if (code == greek_omicron_tonos) {
        return greek_omicron_tonos_lower;
    }
    if (code == greek_ups_omega_first || code == greek_ups_omega_last) {
        return code + greek_ups_omega_shift;
    }
    return code;
}

static uint32_t fold_greek_ext(uint32_t code) {
    if (code >= greek_archaic_first && code <= greek_archaic_last) {
        return fold_even_pair(code);
    }
    if (code == greek_pamphylian || code == greek_san_upper) {
        return code + 1;
    }
    if (code == greek_yot_upper) {
        return greek_yot_lower;
    }
    if (code == greek_kai_upper) {
        return greek_kai_lower;
    }
    if (code >= greek_coptic_first && code <= greek_coptic_last) {
        return fold_even_pair(code);
    }
    return code == greek_sho_upper ? greek_sho_lower : code;
}

static uint32_t fold_greek_symbols(uint32_t code) {
    if (code == greek_theta_symbol) {
        return greek_theta_lower;
    }
    if (code == greek_lunate_upper) {
        return greek_lunate_lower;
    }
    if (code >= greek_reversed_first && code <= greek_reversed_last) {
        return code - greek_reversed_shift;
    }
    return code;
}

static uint32_t fold_greek(uint32_t code) {
    if (code >= greek_upper_first && code <= greek_upper_last && code != greek_reserved) {
        return code + fold_distance;
    }
    if (code == greek_final_sigma) {
        return greek_sigma;
    }
    uint32_t accented = fold_greek_accent(code);
    uint32_t extended = accented != code ? accented : fold_greek_ext(code);
    return extended != code ? extended : fold_greek_symbols(code);
}

static uint32_t fold_cyrillic_pairs(uint32_t code) {
    bool in_a = code >= cyrillic_pair_a_first && code <= cyrillic_pair_a_last;
    bool in_b = code >= cyrillic_pair_b_first && code <= cyrillic_pair_b_last;
    bool in_c = code >= cyrillic_pair_c_first && code <= cyrillic_pair_c_last;
    if (in_a || in_b || in_c) {
        return fold_even_pair(code);
    }
    if (code >= cyrillic_odd_first && code <= cyrillic_odd_last) {
        return (code & 1u) != 0 ? code + 1 : code;
    }
    return code;
}

static uint32_t fold_cyrillic(uint32_t code) {
    if (code >= cyrillic_upper_first && code <= cyrillic_upper_last) {
        return code + fold_distance;
    }
    if (code >= cyrillic_ext_first && code <= cyrillic_ext_last) {
        return code + cyrillic_ext_distance;
    }
    if (code == cyrillic_palochka) {
        return cyrillic_palochka_lower;
    }
    return fold_cyrillic_pairs(code);
}

static uint32_t fold_code(uint32_t code) {
    if (code < latin_end) {
        return fold_latin(code);
    }
    if (code >= greek_block_first && code <= greek_block_last) {
        return fold_greek(code);
    }
    if (code >= cyrillic_block_first && code <= cyrillic_block_last) {
        return fold_cyrillic(code);
    }
    return code;
}

static uint32_t utf8_width(uint32_t lead) {
    if (lead < utf8_limit_one) {
        return 1;
    }
    if ((lead & utf8_lead_three) == utf8_lead_two) {
        return utf8_two_bytes;
    }
    if ((lead & utf8_lead_four) == utf8_lead_three) {
        return utf8_three_bytes;
    }
    return (lead & utf8_check_four) == utf8_lead_four ? utf8_max_bytes : 1;
}

static uint32_t utf8_lead_mask(uint32_t width) {
    if (width == utf8_two_bytes) {
        return utf8_mask_two;
    }
    if (width == utf8_three_bytes) {
        return utf8_mask_three;
    }
    return width == utf8_max_bytes ? utf8_mask_four : utf8_mask_ascii;
}

static bool overlong_code(uint32_t width, uint32_t code) {
    if (width == utf8_two_bytes) {
        return code < utf8_limit_one;
    }
    if (width == utf8_three_bytes) {
        return code < utf8_limit_two;
    }
    return width == utf8_max_bytes && code < utf8_limit_three;
}

static uint32_t sequence_code(const uint8_t *bytes, uint32_t width) {
    uint32_t code = bytes[0] & utf8_lead_mask(width);
    for (uint32_t i = 1; i < width; i++) {
        uint32_t next = bytes[i];
        if ((next & utf8_cont_mask) != utf8_cont_tag) {
            return UINT32_MAX;
        }
        code = (code << utf8_shift) | (next & utf8_cont_bits);
    }
    return overlong_code(width, code) ? UINT32_MAX : code;
}

static uint32_t decode_code(TableBytes text, uint32_t *offset) {
    uint32_t lead = text.bytes[*offset];
    uint32_t width = utf8_width(lead);
    if (width == 1 || *offset + width > text.length) {
        (*offset)++;
        return lead;
    }
    uint32_t code = sequence_code(text.bytes + *offset, width);
    if (code == UINT32_MAX) {
        (*offset)++;
        return lead;
    }
    *offset += width;
    return code;
}

static uint32_t encode_tail(uint32_t code, uint32_t count, uint8_t *out) {
    for (uint32_t i = count - 1; i > 0; i--) {
        out[i] = (utf8_cont_tag | (code & utf8_cont_bits)) & UINT8_MAX;
        code >>= utf8_shift;
    }
    uint32_t lead = count == utf8_two_bytes ? utf8_lead_two : (count == utf8_three_bytes ? utf8_lead_three : utf8_lead_four);
    out[0] = (lead | code) & UINT8_MAX;
    return count;
}

static uint32_t encode_utf8(uint32_t code, uint8_t *out) {
    if (code < utf8_limit_one) {
        out[0] = code & UINT8_MAX;
        return 1;
    }
    if (code < utf8_limit_two) {
        return encode_tail(code, utf8_two_bytes, out);
    }
    uint32_t count = code < utf8_limit_three ? utf8_three_bytes : utf8_max_bytes;
    return encode_tail(code, count, out);
}

static uint32_t folded(uint32_t byte) {
    return byte >= 'A' && byte <= 'Z' ? byte + fold_distance : byte;
}

static bool found_at(TableBytes value, uint32_t offset, TableBytes bound) {
    bool equal = true;
    for (uint32_t i = 0; equal && i < bound.length; i++) {
        equal = folded(value.bytes[offset + i]) == folded(bound.bytes[i]);
    }
    return equal;
}

static bool contains(TableBytes value, TableBytes bound) {
    if (bound.length > value.length) {
        return false;
    }
    for (uint32_t offset = 0; offset + bound.length <= value.length; offset++) {
        if (found_at(value, offset, bound)) {
            return true;
        }
    }
    return false;
}

static int32_t compared(TableBytes first, TableBytes second) {
    uint32_t shorter = table_less(first.length, second.length);
    for (uint32_t i = 0; i < shorter; i++) {
        if (first.bytes[i] != second.bytes[i]) {
            return first.bytes[i] < second.bytes[i] ? -1 : 1;
        }
    }
    if (first.length == second.length) {
        return 0;
    }
    return first.length < second.length ? -1 : 1;
}

bool table_text_passes(TableBytes value, uint32_t operation, TableBytes bound) {
    switch (operation) {
    case table_filter_contains: return contains(value, bound);
    case table_filter_equal: return compared(value, bound) == 0;
    case table_filter_at_least: return compared(value, bound) >= 0;
    case table_filter_at_most: return compared(value, bound) <= 0;
    default: return false;
    }
}

static bool is_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

typedef struct {
    uint64_t number;
    uint32_t decimals;
    uint32_t digits;
    bool point;
} Reading;

static bool read_byte(Reading *reading, uint8_t byte, uint32_t precision) {
    if (byte == '.' && !reading->point) {
        reading->point = true;
        return true;
    }
    if (!is_digit(byte) || reading->digits >= digits_cap || (reading->point && reading->decimals >= precision)) {
        return false;
    }
    reading->number = reading->number * decimal_base + (uint64_t)(byte - '0');
    reading->digits++;
    reading->decimals += reading->point ? 1 : 0;
    return true;
}

static bool padded(Reading *reading, uint32_t precision) {
    bool fine = reading->digits > 0;
    for (uint32_t i = reading->decimals; fine && i < precision; i++) {
        fine = reading->digits < digits_cap;
        reading->number *= decimal_base;
        reading->digits++;
    }
    return fine;
}

bool table_parse_fixed(TableBytes text, uint32_t precision, int64_t *value) {
    Reading reading = {0, 0, 0, false};
    bool negative = text.length > 0 && text.bytes[0] == '-';
    bool fine = true;
    for (uint32_t i = negative ? 1 : 0; fine && i < text.length; i++) {
        fine = read_byte(&reading, text.bytes[i], precision);
    }
    fine = fine && padded(&reading, precision);
    int64_t magnitude = (int64_t)reading.number;
    *value = fine ? (negative ? -magnitude : magnitude) : 0;
    return fine;
}

int32_t table_text_compare(TableBytes first, TableBytes second) {
    uint32_t first_at = 0;
    uint32_t second_at = 0;
    while (first_at < first.length && second_at < second.length) {
        uint32_t left = fold_code(decode_code(first, &first_at));
        uint32_t right = fold_code(decode_code(second, &second_at));
        if (left != right) {
            return left < right ? -1 : 1;
        }
    }
    if (first_at == first.length && second_at == second.length) {
        return 0;
    }
    return first_at == first.length ? -1 : 1;
}

int64_t table_text_key(TableBytes text) {
    int64_t key = 0;
    uint32_t offset = 0;
    uint32_t packed = 0;
    uint8_t utf8[utf8_max_bytes];
    while (offset < text.length && packed < key_bytes) {
        uint32_t count = encode_utf8(fold_code(decode_code(text, &offset)), utf8);
        for (uint32_t i = 0; i < count && packed < key_bytes; i++) {
            key = key << bits_per_byte | utf8[i];
            packed++;
        }
    }
    return key << ((key_bytes - packed) * bits_per_byte);
}

int64_t table_digits_key(TableBytes text) {
    int64_t key = 0;
    uint32_t digits = 0;
    for (uint32_t i = 0; i < text.length && digits < digits_cap; i++) {
        if (is_digit(text.bytes[i])) {
            key = key * decimal_base + (text.bytes[i] - '0');
            digits++;
        }
    }
    return key;
}
