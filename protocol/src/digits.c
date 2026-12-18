#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum {
    limb_cap = protocol_limb_cap,
    limb_digits = 9,
    limb_base = 1000000000,
    five_power = 1220703125,
    five_power_count = 13,
    two_power = 268435456,
    two_power_count = 28,
    kept_digits = 18,
    precision_cap = 17,
    positional_below = 6,
    positional_high = 21,
    exponent_bias = 1075,
    fraction_bits = 52,
    exponent_field = 0x7FF,
    sign_shift = 63,
    integer_shift_cap = 10,
    round_half = 5,
    decimal_base = 10,
    base_two = 2
};

static const uint64_t fraction_mask = 4503599627370495;
static const uint64_t hidden_bit = 4503599627370496;
static const uint8_t digit_text[] = "0123456789";

typedef struct {
    uint32_t *limbs;
    uint32_t count;
} Bignum;

typedef struct {
    uint8_t digits[kept_digits];
    uint32_t total;
    uint32_t exponent;
    bool sticky;
} Expansion;

typedef struct {
    uint8_t digits[kept_digits];
    uint32_t count;
    uint32_t exponent;
} Rounded;

enum { order_less = 0, order_equal = 1, order_greater = 2 };

static void big_set(Bignum *big, uint64_t value) {
    big->count = 0;
    uint64_t rest = value;
    do {
        big->limbs[big->count] = rest % limb_base;
        rest /= limb_base;
        big->count++;
    } while (rest > 0);
}

static void big_multiply(Bignum *big, uint32_t factor) {
    uint64_t carry = 0;
    for (uint32_t i = 0; i < big->count; i++) {
        uint64_t product = (uint64_t)big->limbs[i] * factor + carry;
        big->limbs[i] = product % limb_base;
        carry = product / limb_base;
    }
    while (carry > 0 && big->count < limb_cap) {
        big->limbs[big->count] = carry % limb_base;
        carry /= limb_base;
        big->count++;
    }
}

static void big_power(Bignum *big, uint32_t exponent, uint32_t base) {
    uint32_t chunk = base == round_half ? five_power : two_power;
    uint32_t step = base == round_half ? five_power_count : two_power_count;
    uint32_t rest = exponent;
    while (rest >= step) {
        big_multiply(big, chunk);
        rest -= step;
    }
    uint32_t last = 1;
    for (uint32_t i = 0; i < rest; i++) {
        last *= base;
    }
    big_multiply(big, last);
}

static uint32_t limb_digit(uint32_t limb, uint32_t position) {
    uint32_t value = limb;
    for (uint32_t i = position; i + 1 < limb_digits; i++) {
        value /= decimal_base;
    }
    return value % decimal_base;
}

static uint32_t top_digits(uint32_t limb) {
    uint32_t count = 1;
    for (uint32_t value = limb; value >= decimal_base; value /= decimal_base) {
        count++;
    }
    return count;
}

static void expand(const Bignum *big, Expansion *expansion) {
    uint32_t top = top_digits(big->limbs[big->count - 1]);
    expansion->total = top + (big->count - 1) * limb_digits;
    expansion->sticky = false;
    for (uint32_t i = 0; i < expansion->total; i++) {
        uint32_t position = i + limb_digits - top;
        uint32_t digit = limb_digit(big->limbs[big->count - 1 - position / limb_digits], position % limb_digits);
        if (i < kept_digits) {
            expansion->digits[i] = digit & UINT8_MAX;
        } else if (digit != 0) {
            expansion->sticky = true;
        }
    }
}

static bool rounds_up(const Expansion *expansion, uint32_t precision) {
    if (precision >= expansion->total) {
        return false;
    }
    bool sticky = expansion->sticky;
    for (uint32_t i = precision + 1; i < kept_digits && i < expansion->total; i++) {
        sticky = sticky || expansion->digits[i] != 0;
    }
    uint32_t next = expansion->digits[precision];
    bool odd = (expansion->digits[precision - 1] & 1) != 0;
    return next > round_half || (next == round_half && (sticky || odd));
}

static void round_to(const Expansion *expansion, uint32_t precision, uint32_t exponent, Rounded *rounded) {
    uint32_t count = precision < expansion->total ? precision : expansion->total;
    memcpy(rounded->digits, expansion->digits, count);
    rounded->count = count;
    rounded->exponent = exponent;
    uint32_t carry = rounds_up(expansion, precision) ? 1 : 0;
    for (uint32_t i = count; i > 0 && carry != 0; i--) {
        uint32_t digit = rounded->digits[i - 1] + carry;
        carry = digit == decimal_base ? 1 : 0;
        rounded->digits[i - 1] = (digit % decimal_base) & UINT8_MAX;
    }
    if (carry != 0) {
        rounded->digits[0] = 1;
        rounded->count = 1;
        rounded->exponent++;
    }
    while (rounded->count > 1 && rounded->digits[rounded->count - 1] == 0) {
        rounded->count--;
    }
}

static uint32_t compare(const Rounded *rounded, const Expansion *bound) {
    if (rounded->exponent != bound->exponent) {
        return rounded->exponent < bound->exponent ? order_less : order_greater;
    }
    for (uint32_t i = 0; i < kept_digits; i++) {
        uint32_t mine = i < rounded->count ? rounded->digits[i] : 0;
        uint32_t theirs = i < bound->total ? bound->digits[i] : 0;
        if (mine != theirs) {
            return mine < theirs ? order_less : order_greater;
        }
    }
    return bound->sticky ? order_less : order_equal;
}

static bool inside(const Rounded *rounded, const Expansion *bounds, bool even) {
    uint32_t low = compare(rounded, &bounds[0]);
    uint32_t high = compare(rounded, &bounds[1]);
    bool above = low == order_greater || (even && low == order_equal);
    bool below = high == order_less || (even && high == order_equal);
    return above && below;
}

static void write_digit(ProtocolWriter *writer, const Rounded *rounded, uint32_t position) {
    uint32_t digit = position < rounded->count ? rounded->digits[position] : 0;
    writer_raw(writer, digit_text + digit, 1);
}

static void write_positional(ProtocolWriter *writer, const Rounded *rounded) {
    if (rounded->exponent < number_bias) {
        writer_text(writer, "0.");
        for (uint32_t i = rounded->exponent + 1; i < number_bias; i++) {
            writer_raw(writer, "0", 1);
        }
        for (uint32_t i = 0; i < rounded->count; i++) {
            write_digit(writer, rounded, i);
        }
        return;
    }
    uint32_t whole = rounded->exponent - number_bias + 1;
    for (uint32_t i = 0; i < whole || i < rounded->count; i++) {
        if (i == whole) {
            writer_raw(writer, ".", 1);
        }
        write_digit(writer, rounded, i);
    }
}

static void write_scientific(ProtocolWriter *writer, const Rounded *rounded) {
    write_digit(writer, rounded, 0);
    if (rounded->count > 1) {
        writer_raw(writer, ".", 1);
    }
    for (uint32_t i = 1; i < rounded->count; i++) {
        write_digit(writer, rounded, i);
    }
    bool negative = rounded->exponent < number_bias;
    writer_raw(writer, negative ? "e-" : "e", negative ? sizeof "e-" - 1 : 1);
    writer_unsigned(writer, negative ? number_bias - rounded->exponent : rounded->exponent - number_bias, 1);
}

static void write_rounded(ProtocolWriter *writer, const Rounded *rounded) {
    bool positional = rounded->exponent + positional_below >= number_bias && rounded->exponent < number_bias + positional_high;
    if (positional) {
        write_positional(writer, rounded);
    } else {
        write_scientific(writer, rounded);
    }
}

static void expand_at(uint32_t *limbs, uint64_t mantissa, uint32_t binary, Expansion *expansion) {
    Bignum big = {limbs, 0};
    big_set(&big, mantissa);
    if (binary >= exponent_bias) {
        big_power(&big, binary - exponent_bias, base_two);
    } else {
        big_power(&big, exponent_bias - binary, round_half);
    }
    expand(&big, expansion);
    expansion->exponent = number_bias + expansion->total - 1;
    expansion->exponent -= binary >= exponent_bias ? 0 : exponent_bias - binary;
}

static void expand_bounds(uint32_t *limbs, uint64_t mantissa, uint32_t binary, Expansion *bounds) {
    bool closer = mantissa == hidden_bit && binary > 1;
    uint64_t scale = closer ? base_two * base_two : base_two;
    expand_at(limbs, mantissa * scale - 1, binary - (closer ? base_two : 1), &bounds[0]);
    expand_at(limbs, mantissa * base_two + 1, binary - 1, &bounds[1]);
}

static void write_fraction(ProtocolWriter *writer, uint32_t *limbs, uint64_t mantissa, uint32_t binary) {
    Expansion value;
    Expansion bounds[base_two];
    Rounded rounded;
    expand_at(limbs, mantissa, binary, &value);
    expand_bounds(limbs, mantissa, binary, bounds);
    for (uint32_t precision = 1; precision <= precision_cap; precision++) {
        round_to(&value, precision, value.exponent, &rounded);
        if (precision == precision_cap || inside(&rounded, bounds, (mantissa & 1) == 0)) {
            write_rounded(writer, &rounded);
            return;
        }
    }
}

static bool integral(uint64_t mantissa, uint32_t field, uint64_t *integer) {
    uint32_t binary = field == 0 ? 1 : field;
    if (binary >= exponent_bias) {
        uint32_t shift = binary - exponent_bias;
        *integer = shift <= integer_shift_cap ? mantissa << shift : 0;
        return shift <= integer_shift_cap;
    }
    uint32_t shift = exponent_bias - binary;
    if (shift > fraction_bits || (mantissa & (((uint64_t)1 << shift) - 1)) != 0) {
        return false;
    }
    *integer = mantissa >> shift;
    return true;
}

void writer_number(ProtocolWriter *writer, double value, uint32_t *limbs) {
    uint64_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    uint32_t field = (bits >> fraction_bits) & exponent_field;
    if (field == exponent_field) {
        writer_text(writer, "null");
        return;
    }
    if ((bits >> sign_shift) != 0) {
        writer_raw(writer, "-", 1);
    }
    uint64_t mantissa = (bits & fraction_mask) | (field == 0 ? 0 : hidden_bit);
    uint64_t integer = 0;
    if (mantissa == 0 || integral(mantissa, field, &integer)) {
        writer_unsigned(writer, integer, 1);
        return;
    }
    write_fraction(writer, limbs, mantissa, field == 0 ? 1 : field);
}
