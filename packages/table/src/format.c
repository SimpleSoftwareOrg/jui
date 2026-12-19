#include "parts.h"

enum {
    decimal_base = 10,
    group_digits = 3,
    precision_cap = 18
};

static const uint8_t decimal_digits[] = "0123456789";

static uint32_t put(uint8_t *out, uint32_t used, uint8_t byte) {
    out[used] = byte;
    return used + 1;
}

static uint64_t magnitude(int64_t value) {
    return value < 0 ? (uint64_t)(-(value + 1)) + 1 : (uint64_t)value;
}

static uint32_t reversed(uint64_t number, uint32_t precision, uint8_t *digits) {
    uint32_t count = 0;
    uint32_t place = 0;
    do {
        if (precision > 0 && place == precision) {
            count = put(digits, count, '.');
        } else if (place > precision && (place - precision) % group_digits == 0) {
            count = put(digits, count, ',');
        }
        count = put(digits, count, decimal_digits[number % decimal_base]);
        number /= decimal_base;
        place++;
    } while (number > 0 || place <= precision);
    return count;
}

uint32_t table_format_fixed(int64_t value, uint32_t precision, uint8_t *out, uint32_t capacity) {
    uint8_t digits[table_fixed_bytes];
    uint32_t count = reversed(magnitude(value), table_less(precision, precision_cap), digits);
    uint32_t length = count + (value < 0 ? 1 : 0);
    if (length > capacity) {
        return 0;
    }
    uint32_t used = value < 0 ? put(out, 0, '-') : 0;
    for (uint32_t i = 0; i < count; i++) {
        used = put(out, used, digits[count - 1 - i]);
    }
    return used;
}

static bool special(uint8_t byte) {
    return byte == ',' || byte == '"' || byte == '\n' || byte == '\r';
}

static uint32_t needed(const uint8_t *text, uint32_t length, bool *quoted) {
    uint32_t total = length;
    *quoted = false;
    for (uint32_t i = 0; i < length; i++) {
        *quoted = *quoted || special(text[i]);
        total += text[i] == '"' ? 1 : 0;
    }
    return *quoted ? total + table_halves : total;
}

uint32_t table_csv_field(const uint8_t *text, uint32_t length, uint8_t *out, uint32_t capacity) {
    bool quoted = false;
    uint32_t total = needed(text, length, &quoted);
    if (total > capacity) {
        return total;
    }
    uint32_t used = quoted ? put(out, 0, '"') : 0;
    for (uint32_t i = 0; i < length; i++) {
        used = text[i] == '"' ? put(out, used, '"') : used;
        used = put(out, used, text[i]);
    }
    if (quoted) {
        (void)put(out, used, '"');
    }
    return total;
}
