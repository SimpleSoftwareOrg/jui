#include "parts.h"

enum {
    decimal_base = 10,
    key_bytes = 7,
    bits_per_byte = 8,
    digits_cap = 18,
    fold_distance = 32
};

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

int64_t table_text_key(TableBytes text) {
    int64_t key = 0;
    for (uint32_t i = 0; i < key_bytes; i++) {
        uint32_t byte = i < text.length ? folded(text.bytes[i]) : 0;
        key = key << bits_per_byte | byte;
    }
    return key;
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
