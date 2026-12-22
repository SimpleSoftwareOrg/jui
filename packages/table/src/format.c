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

static uint32_t put_whole(uint8_t *out, uint32_t used, uint32_t value) {
    uint32_t place = 1;
    while (value / place >= decimal_base) {
        place *= decimal_base;
    }
    uint32_t next = used;
    while (place > 0) {
        next = put(out, next, decimal_digits[value / place % decimal_base]);
        place /= decimal_base;
    }
    return next;
}

static uint32_t put_pair(uint8_t *out, uint32_t used, uint32_t value) {
    uint32_t next = put(out, used, ':');
    next = put(out, next, decimal_digits[value / decimal_base]);
    return put(out, next, decimal_digits[value % decimal_base]);
}

uint32_t table_format_elapsed(uint32_t elapsed, uint8_t *out, uint32_t capacity) {
    if (capacity < table_elapsed_bytes) {
        return 0;
    }
    uint32_t seconds = elapsed / table_ms_per_second;
    uint32_t minutes = seconds / table_seconds_per_minute;
    uint32_t used = put_whole(out, 0, minutes / table_minutes_per_hour);
    used = put_pair(out, used, minutes % table_minutes_per_hour);
    return put_pair(out, used, seconds % table_seconds_per_minute);
}

bool table_csv_special(uint32_t byte) {
    return byte == ',' || byte == '"' || byte == '\n' || byte == '\r';
}
