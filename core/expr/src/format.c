#include "format.h"

enum {
    digit_buffer = 24,
    group_size = 3,
    decimal_base = 10
};

static const uint8_t digit_glyphs[] = "0123456789";
static const uint8_t minus_sign[] = "-";
static const uint8_t decimal_point[] = ".";
static const uint8_t group_separator[] = ",";

typedef struct {
    uint8_t digits[digit_buffer];
    uint32_t count;
    bool negative;
} Digits;

bool scratch_put(JuiExpr *expr, const uint8_t *bytes, uint32_t length) {
    if (length > jui_expr_scratch_bytes - expr->scratch_used) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        expr->scratch[expr->scratch_used + i] = bytes[i];
    }
    expr->scratch_used += length;
    return true;
}

static bool scale_up(int64_t *mantissa, uint32_t steps) {
    for (uint32_t i = 0; i < steps; i++) {
        if (*mantissa > INT64_MAX / decimal_base || *mantissa < INT64_MIN / decimal_base) {
            return false;
        }
        *mantissa *= decimal_base;
    }
    return true;
}

static int64_t scale_down(int64_t mantissa, uint32_t steps) {
    int64_t divisor = 1;
    for (uint32_t i = 0; i < steps; i++) {
        divisor *= decimal_base;
    }
    int64_t quotient = mantissa / divisor;
    int64_t remainder = mantissa % divisor;
    int64_t magnitude = remainder < 0 ? -remainder : remainder;
    if (magnitude >= divisor - magnitude) {
        quotient += mantissa < 0 ? -1 : 1;
    }
    return quotient;
}

static bool rounded(JuiNumber number, uint32_t decimals, int64_t *mantissa) {
    *mantissa = number.mantissa;
    if (number.scale > decimals) {
        *mantissa = scale_down(number.mantissa, number.scale - decimals);
        return true;
    }
    return scale_up(mantissa, decimals - number.scale);
}

static void split_digits(int64_t mantissa, Digits *digits) {
    int64_t rest = mantissa > 0 ? -mantissa : mantissa;
    digits->negative = mantissa < 0;
    digits->count = 0;
    do {
        digits->digits[digits->count] = digit_glyphs[-(rest % decimal_base)];
        digits->count++;
        rest /= decimal_base;
    } while (rest != 0 && digits->count < digit_buffer);
}

static bool put_digit(JuiExpr *expr, const Digits *digits, uint32_t position) {
    return scratch_put(expr, &digits->digits[position], 1);
}

static bool put_whole(JuiExpr *expr, const Digits *digits, uint32_t whole, bool grouping) {
    bool fine = !digits->negative || scratch_put(expr, minus_sign, 1);
    for (uint32_t i = 0; i < whole && fine; i++) {
        uint32_t remaining = whole - i;
        fine = put_digit(expr, digits, digits->count - 1 - i);
        if (fine && grouping && remaining > 1 && (remaining - 1) % group_size == 0) {
            fine = scratch_put(expr, group_separator, 1);
        }
    }
    return fine;
}

static void pad_digits(Digits *digits, uint32_t decimals) {
    while (digits->count <= decimals && digits->count < digit_buffer) {
        digits->digits[digits->count] = digit_glyphs[0];
        digits->count++;
    }
}

static uint32_t kept_fraction(const Digits *digits, uint32_t decimals, bool trim) {
    uint32_t fraction = decimals;
    while (trim && fraction > 0 && digits->digits[decimals - fraction] == digit_glyphs[0]) {
        fraction--;
    }
    return fraction;
}

static bool put_fraction(JuiExpr *expr, const Digits *digits, uint32_t decimals, uint32_t fraction) {
    bool fine = fraction == 0 || scratch_put(expr, decimal_point, 1);
    for (uint32_t i = 0; i < fraction && fine; i++) {
        fine = put_digit(expr, digits, decimals - 1 - i);
    }
    return fine;
}

JuiExprStatus format_number(JuiExpr *expr, JuiNumber number, NumberStyle style, JuiBytes *text) {
    int64_t mantissa = 0;
    if (style.decimals > jui_data_scale_cap || !rounded(number, style.decimals, &mantissa)) {
        return jui_expr_type_error;
    }
    Digits digits;
    split_digits(mantissa, &digits);
    pad_digits(&digits, style.decimals);
    uint32_t start = expr->scratch_used;
    uint32_t fraction = kept_fraction(&digits, style.decimals, style.trim);
    bool fine = put_whole(expr, &digits, digits.count - style.decimals, style.grouping);
    if (!fine || !put_fraction(expr, &digits, style.decimals, fraction)) {
        return jui_expr_full;
    }
    text->bytes = expr->scratch + start;
    text->length = expr->scratch_used - start;
    return jui_expr_ok;
}

JuiExprStatus jui_expr_format(JuiExpr *expr, JuiNumber number, JuiNumberStyle style, JuiBytes *text) {
    NumberStyle inner = {style.decimals, style.grouping, style.trim};
    return format_number(expr, number, inner, text);
}
