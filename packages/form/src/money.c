#include "packages/form/money.h"

enum {
    decimal_base = 10,
    group_digits = 3,
    code_bytes = 3,
    digits_cap = 4,
    usual_digits = 2
};

static const int64_t minor_limit = INT64_MAX / decimal_base - decimal_base;

enum {
    zero_digit_bytes = 51,
    three_digit_bytes = 21
};

typedef struct {
    uint8_t zero_digit[zero_digit_bytes];
    uint8_t three_digit[three_digit_bytes];
} MoneyCodes;

static const MoneyCodes codes = {"JPYKRWVNDCLPISKUGXXAFXOFBIFDJFGNFKMFPYGRWFUYIVUVXPF", "BHDKWDOMRJODTNDIQDLYD"};

static bool same_code(const uint8_t *first, const uint8_t *second) {
    bool same = true;
    for (uint32_t i = 0; i < code_bytes; i++) {
        same = same && first[i] == second[i];
    }
    return same;
}

static bool listed(const uint8_t *list, uint32_t bytes, const uint8_t *code) {
    bool found = false;
    for (uint32_t i = 0; i + code_bytes <= bytes; i += code_bytes) {
        found = found || same_code(list + i, code);
    }
    return found;
}

uint32_t form_currency_digits(const uint8_t *code) {
    if (listed(codes.zero_digit, sizeof codes.zero_digit, code)) {
        return 0;
    }
    return listed(codes.three_digit, sizeof codes.three_digit, code) ? code_bytes : usual_digits;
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
        count = put(digits, count, ('0' + number % decimal_base) & UINT8_MAX);
        number /= decimal_base;
        place++;
    } while (number > 0 || place <= style.digits);
    return count;
}

uint32_t form_money_format(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity) {
    uint8_t digits[form_money_bytes];
    uint64_t magnitude = minor < 0 ? (uint64_t)(-(minor + 1)) + 1 : (uint64_t)minor;
    style.digits = style.digits < digits_cap ? style.digits : digits_cap;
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
    const uint8_t *bytes;
    uint32_t length;
    uint32_t decimal;
} MoneyRead;

static bool separates(uint8_t byte) {
    return byte == ',' || byte == '.';
}

static uint32_t digits_after(const MoneyRead *read, uint32_t place) {
    uint32_t end = place + 1;
    while (end < read->length && digit(read->bytes[end])) {
        end++;
    }
    return end - place - 1;
}

static uint32_t decimal_of(const MoneyRead *read, FormMoneyStyle style) {
    uint32_t last = read->length;
    for (uint32_t i = 0; i < read->length; i++) {
        last = separates(read->bytes[i]) ? i : last;
    }
    bool alone = last < read->length && style.digits > 0;
    for (uint32_t i = 0; alone && i < last; i++) {
        alone = read->bytes[i] != read->bytes[last];
    }
    bool grouping = alone && read->bytes[last] == style.group && digits_after(read, last) == group_digits;
    return alone && !grouping ? last : read->length;
}

static bool read_byte(const MoneyRead *read, uint32_t place, int64_t *minor) {
    uint8_t byte = read->bytes[place];
    if (digit(byte)) {
        return accumulate(minor, byte);
    }
    bool groups = separates(byte) && place < read->decimal && digits_after(read, place) == group_digits;
    return place == read->decimal || groups || (byte == ' ' && place < read->decimal);
}

static bool scale(int64_t *minor, uint32_t fraction, uint32_t digits) {
    for (uint32_t i = fraction; i < digits; i++) {
        if (!accumulate(minor, '0')) {
            return false;
        }
    }
    return fraction <= digits;
}

static bool has_inner(const MoneyRead *read, uint32_t first, uint32_t last) {
    bool found = false;
    for (uint32_t i = first + 1; i < last; i++) {
        found = found || separates(read->bytes[i]);
    }
    return found;
}

static void strip_ends(MoneyRead *read, uint32_t first, uint32_t last) {
    uint32_t start = 0;
    uint32_t end = read->length;
    if (has_inner(read, first, last)) {
        while (start < first && separates(read->bytes[start])) {
            start++;
        }
        while (end > last + 1 && separates(read->bytes[end - 1])) {
            end--;
        }
    }
    if (end - 1 > last + 1 && read->bytes[last + 1] == '(' && read->bytes[end - 1] == ')') {
        end = last + 1;
    }
    read->bytes += start;
    read->length = end - start;
}

static bool trim_outer(MoneyRead *read) {
    uint32_t first = read->length;
    uint32_t last = 0;
    for (uint32_t i = 0; i < read->length; i++) {
        first = digit(read->bytes[i]) && first == read->length ? i : first;
        last = digit(read->bytes[i]) ? i : last;
    }
    if (first == read->length) {
        return false;
    }
    strip_ends(read, first, last);
    return true;
}

bool form_money_parse(const uint8_t *text, uint32_t length, FormMoneyStyle style, int64_t *minor) {
    bool negative = length > 0 && text[0] == '-';
    MoneyRead read = {text, length, length};
    if (negative) {
        read.bytes++;
        read.length--;
    }
    bool valid = trim_outer(&read);
    read.decimal = valid ? decimal_of(&read, style) : read.length;
    int64_t total = 0;
    for (uint32_t i = 0; i < read.length && valid; i++) {
        valid = read_byte(&read, i, &total);
    }
    valid = valid && scale(&total, read.decimal < read.length ? read.length - read.decimal - 1 : 0, style.digits);
    *minor = negative ? -total : total;
    return valid;
}
