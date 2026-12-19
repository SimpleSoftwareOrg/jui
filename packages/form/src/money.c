#include "parts.h"

enum {
    decimal_base = 10,
    group_digits = 3,
    code_bytes = 3,
    digits_cap = 4
};

static const int64_t minor_limit = INT64_MAX / decimal_base - decimal_base;
static const uint8_t decimal_digits[] = "0123456789";
static const uint8_t zero_digit_codes[] = "JPYKRWVNDCLPISKUGXXAFXOF";
static const uint8_t three_digit_codes[] = "BHDKWDOMRJODTNDIQDLYD";

static bool same_code(const uint8_t *first, const uint8_t *second) {
    bool same = true;
    for (uint32_t i = 0; i < code_bytes; i++) {
        same = same && first[i] == second[i];
    }
    return same;
}

static bool listed(const uint8_t *codes, uint32_t bytes, const uint8_t *code) {
    bool found = false;
    for (uint32_t i = 0; i + code_bytes <= bytes; i += code_bytes) {
        found = found || same_code(codes + i, code);
    }
    return found;
}

uint32_t form_currency_digits(const uint8_t *code) {
    if (listed(zero_digit_codes, sizeof zero_digit_codes - 1, code)) {
        return 0;
    }
    return listed(three_digit_codes, sizeof three_digit_codes - 1, code) ? code_bytes : form_halves;
}

static uint32_t put(uint8_t *out, uint32_t used, uint8_t byte) {
    out[used] = byte;
    return used + 1;
}

static uint32_t reversed(uint64_t number, FormMoneyStyle style, uint8_t *digits) {
    uint32_t count = 0;
    uint32_t place = 0;
    do {
        if (style.digits > 0 && place == style.digits) {
            count = put(digits, count, style.decimal);
        } else if (place > style.digits && (place - style.digits) % group_digits == 0 && style.group != 0) {
            count = put(digits, count, style.group);
        }
        count = put(digits, count, decimal_digits[number % decimal_base]);
        number /= decimal_base;
        place++;
    } while (number > 0 || place <= style.digits);
    return count;
}

uint32_t form_money_format(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity) {
    uint8_t digits[form_money_bytes * form_halves];
    uint64_t magnitude = minor < 0 ? (uint64_t)(-(minor + 1)) + 1 : (uint64_t)minor;
    style.digits = form_less(style.digits, digits_cap);
    uint32_t count = reversed(magnitude, style, digits);
    if (count + (minor < 0 ? 1 : 0) > capacity) {
        return 0;
    }
    uint32_t used = minor < 0 ? put(out, 0, '-') : 0;
    for (uint32_t i = 0; i < count; i++) {
        used = put(out, used, digits[count - 1 - i]);
    }
    return used;
}

static bool digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

static bool accumulate(int64_t *minor, uint8_t byte) {
    if (*minor > minor_limit) {
        return false;
    }
    *minor = *minor * decimal_base + (byte - '0');
    return true;
}

typedef struct {
    int64_t minor;
    uint32_t after;
    bool seen;
    bool fraction;
} MoneyRead;

static bool read_byte(MoneyRead *read, uint8_t byte, FormMoneyStyle style) {
    bool point = byte == style.decimal && !read->fraction && style.digits > 0;
    bool grouping = byte == style.group && !read->fraction;
    if (!digit(byte)) {
        read->fraction = read->fraction || point;
        return point || grouping;
    }
    read->seen = true;
    read->after += read->fraction ? 1 : 0;
    return accumulate(&read->minor, byte);
}

static bool scale(int64_t *minor, uint32_t fraction, uint32_t digits) {
    for (uint32_t i = fraction; i < digits; i++) {
        if (!accumulate(minor, '0')) {
            return false;
        }
    }
    return fraction <= digits;
}

bool form_money_parse(const uint8_t *text, uint32_t length, FormMoneyStyle style, int64_t *minor) {
    bool negative = length > 0 && text[0] == '-';
    MoneyRead read = {0, 0, false, false};
    bool valid = true;
    for (uint32_t i = negative ? 1 : 0; i < length && valid; i++) {
        valid = read_byte(&read, text[i], style);
    }
    valid = valid && read.seen && scale(&read.minor, read.after, style.digits);
    *minor = negative ? -read.minor : read.minor;
    return valid;
}
