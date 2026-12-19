#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum {
    exact_count = 23,
    exact_last = 22,
    significant_cap = 19,
    exponent_clamp = 100000,
    decimal_base = 10
};

static const double exact_powers[exact_count] = {
    1.0,        10.0,       100.0,      1000.0,     10000.0,    100000.0,   1000000.0,  10000000.0,
    100000000.0, 1000000000.0, 1e10,     1e11,       1e12,       1e13,       1e14,       1e15,
    1e16,       1e17,       1e18,       1e19,       1e20,       1e21,       1e22};

typedef struct {
    uint64_t mantissa;
    int32_t exponent;
    uint32_t digits;
    bool negative;
} Decimal;

static uint32_t digit_of(uint8_t byte) {
    return (uint32_t)byte - '0';
}

static void take_digit(Decimal *decimal, uint32_t digit, bool fraction) {
    if (decimal->digits < significant_cap) {
        decimal->mantissa = decimal->mantissa * decimal_base + digit;
        decimal->digits += decimal->mantissa != 0 ? 1 : 0;
        decimal->exponent -= fraction ? 1 : 0;
    } else if (!fraction) {
        decimal->exponent++;
    }
}

static uint32_t read_digits(const ProtocolText *text, uint32_t index, Decimal *decimal, bool fraction) {
    uint32_t place = index;
    while (place < text->length && text->bytes[place] >= '0' && text->bytes[place] <= '9') {
        take_digit(decimal, digit_of(text->bytes[place]), fraction);
        place++;
    }
    return place;
}

static int32_t read_exponent(const ProtocolText *text, uint32_t index) {
    uint32_t place = index;
    bool negative = place < text->length && text->bytes[place] == '-';
    place += place < text->length && (text->bytes[place] == '-' || text->bytes[place] == '+') ? 1 : 0;
    int32_t value = 0;
    while (place < text->length && text->bytes[place] >= '0' && text->bytes[place] <= '9') {
        if (value < exponent_clamp) {
            value = value * decimal_base + (text->bytes[place] - '0');
        }
        place++;
    }
    return negative ? -value : value;
}

static double scaled(double value, int32_t exponent) {
    double result = value;
    int32_t rest = exponent;
    while (rest > exact_last) {
        result *= exact_powers[exact_last];
        rest -= exact_last;
    }
    while (rest < -exact_last) {
        result /= exact_powers[exact_last];
        rest += exact_last;
    }
    return rest >= 0 ? result * exact_powers[rest] : result / exact_powers[-rest];
}

double number_parse(const ProtocolText *text) {
    Decimal decimal = {0, 0, 0, false};
    uint32_t place = 0;
    decimal.negative = text->length > 0 && text->bytes[0] == '-';
    place = read_digits(text, decimal.negative ? 1 : 0, &decimal, false);
    if (place < text->length && text->bytes[place] == '.') {
        place = read_digits(text, place + 1, &decimal, true);
    }
    if (place < text->length && (text->bytes[place] == 'e' || text->bytes[place] == 'E')) {
        decimal.exponent += read_exponent(text, place + 1);
    }
    double value = decimal.mantissa == 0 ? 0.0 : scaled((double)decimal.mantissa, decimal.exponent);
    return decimal.negative ? -value : value;
}

static bool literal_sign(uint8_t byte) {
    return byte == '-' || byte == '+';
}

static bool literal_exponent(uint8_t byte) {
    return byte == 'e' || byte == 'E';
}

static bool literal_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

static uint32_t mantissa_end(const ProtocolText *text, uint32_t *digits, uint32_t *dots) {
    uint32_t place = literal_sign(text->bytes[0]) ? 1 : 0;
    while (place < text->length && !literal_exponent(text->bytes[place])) {
        *digits += literal_digit(text->bytes[place]) ? 1 : 0;
        *dots += text->bytes[place] == '.' ? 1 : 0;
        place++;
    }
    return place;
}

bool number_literal_valid(const ProtocolText *text) {
    uint32_t digits = 0;
    uint32_t dots = 0;
    uint32_t place = mantissa_end(text, &digits, &dots);
    if (digits == 0 || dots > 1 || place == text->length) {
        return digits > 0 && dots <= 1;
    }
    place++;
    place += place < text->length && literal_sign(text->bytes[place]) ? 1 : 0;
    return place < text->length;
}
