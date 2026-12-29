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
    bool groups = (separates(byte) || byte == '\'') && place < read->decimal && digits_after(read, place) == group_digits;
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

enum {
    utf8_mask = 0xC0,
    utf8_cont = 0x80,
    letter_lead_low = 0xC3,
    letter_lead_high = 0xE0
};

static bool letter(const uint8_t *text, uint32_t place) {
    while (place > 0 && (text[place] & utf8_mask) == utf8_cont) {
        place--;
    }
    uint8_t byte = text[place];
    return (byte >= letter_lead_low && byte < letter_lead_high) || (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

static bool skip_sep(const uint8_t *text, uint32_t place) {
    return place > 0 && text[place] == '.' && letter(text, place - 1);
}

typedef struct {
    uint32_t first;
    uint32_t last;
    bool inner;
} MoneySpan;

typedef struct {
    uint32_t open;
    uint32_t start;
    bool negative;
} OuterState;

static bool step_minus(OuterState *state, const MoneySpan *span, bool pre) {
    if (!pre || state->negative || state->start < span->first) {
        return false;
    }
    state->negative = true;
    return true;
}

static bool step_bracket(OuterState *state, uint8_t byte, bool pre) {
    if (pre || (byte == ')' && state->open == 0)) {
        return false;
    }
    state->open = byte == '(' ? state->open + 1 : state->open - 1;
    return true;
}

static bool step_outer(OuterState *state, const MoneySpan *span, uint8_t byte, uint32_t place) {
    bool pre = place < span->first;
    if (byte == '-') {
        return step_minus(state, span, pre);
    }
    if (byte == '(' || byte == ')') {
        return step_bracket(state, byte, pre);
    }
    return true;
}

static bool step_sep(OuterState *state, const MoneySpan *span, const uint8_t *text, uint32_t place) {
    if (!separates(text[place]) || skip_sep(text, place)) {
        return true;
    }
    if (place < span->first) {
        state->start = state->start == span->first ? place : state->start;
        return true;
    }
    return span->inner || state->open > 0 || place == span->last + 1;
}

static bool read_outer(const uint8_t *text, uint32_t limit, MoneySpan *span, bool *negative) {
    OuterState state = {0, span->first, false};
    for (uint32_t i = 0; i < limit; i++) {
        if (i >= span->first && i <= span->last) {
            continue;
        }
        if (!step_outer(&state, span, text[i], i) || !step_sep(&state, span, text, i)) {
            return false;
        }
    }
    *negative = state.negative;
    span->first = span->inner ? span->first : state.start;
    return state.open == 0;
}

static void find_digits(const MoneyRead *read, MoneySpan *span) {
    uint32_t sep = 0;
    for (uint32_t i = 0; i < read->length; i++) {
        if (digit(read->bytes[i])) {
            span->inner = span->inner || sep > span->first;
            span->first = span->first == read->length ? i : span->first;
            span->last = i;
        } else if (separates(read->bytes[i])) {
            sep = i;
        }
    }
}

static bool trim_outer(MoneyRead *read, bool *negative) {
    MoneySpan span = {read->length, 0, false};
    find_digits(read, &span);
    if (span.first == read->length || !read_outer(read->bytes, read->length, &span, negative)) {
        return false;
    }
    uint32_t tail = !span.inner && span.last + 1 < read->length && separates(read->bytes[span.last + 1]) ? 1 : 0;
    read->bytes += span.first;
    read->length = span.last + 1 + tail - span.first;
    return true;
}

uint32_t form_money_decimal(const uint8_t *text, uint32_t length, FormMoneyStyle style) {
    MoneyRead read = {text, length, length};
    return decimal_of(&read, style);
}

bool form_money_parse(const uint8_t *text, uint32_t length, FormMoneyStyle style, int64_t *minor) {
    bool negative = false;
    MoneyRead read = {text, length, length};
    bool valid = trim_outer(&read, &negative);
    read.decimal = valid ? decimal_of(&read, style) : read.length;
    int64_t total = 0;
    for (uint32_t i = 0; i < read.length && valid; i++) {
        valid = read_byte(&read, i, &total);
    }
    valid = valid && scale(&total, read.decimal < read.length ? read.length - read.decimal - 1 : 0, style.digits);
    *minor = negative ? -total : total;
    return valid;
}
