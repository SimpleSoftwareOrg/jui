
#include "core/data/data.h"

enum {
    power_count = jui_data_scale_cap + 1,
    digit_limit = jui_number_base - 1
};

static const double double_powers[power_count] = {
    1.0,
    10.0,
    100.0,
    1000.0,
    10000.0,
    100000.0,
    1000000.0,
    10000000.0,
    100000000.0,
    1000000000.0,
    10000000000.0,
    100000000000.0,
    1000000000000.0,
    10000000000000.0,
    100000000000000.0,
    1000000000000000.0,
    10000000000000000.0,
    100000000000000000.0,
    1000000000000000000.0,
};

static const int64_t whole_powers[power_count] = {
    1,
    10,
    100,
    1000,
    10000,
    100000,
    1000000,
    10000000,
    100000000,
    1000000000,
    10000000000,
    100000000000,
    1000000000000,
    10000000000000,
    100000000000000,
    1000000000000000,
    10000000000000000,
    100000000000000000,
    1000000000000000000,
};

static const double significant_floor = 100000000000000.0;
static const double half = 0.5;

static int64_t whole_of(double magnitude) {
    int64_t whole = 0;
    for (uint32_t place = power_count; place > 0; place--) {
        int64_t digit = 0;
        while (digit < digit_limit && magnitude >= double_powers[place - 1]) {
            magnitude -= double_powers[place - 1];
            digit++;
        }
        whole = whole * jui_number_base + digit;
    }
    return whole;
}

static JuiNumber trimmed(JuiNumber number) {
    while (number.scale > 0 && number.mantissa % jui_number_base == 0) {
        number.mantissa /= jui_number_base;
        number.scale--;
    }
    return number;
}

bool jui_number_from_double(double value, JuiNumber *number) {
    JuiNumber zero = {0, 0};
    *number = zero;
    double magnitude = value < 0 ? -value : value;
    bool representable = magnitude < double_powers[jui_data_scale_cap];
    if (!representable) {
        return false;
    }
    while (number->scale < jui_data_scale_cap && magnitude < significant_floor) {
        magnitude *= double_powers[1];
        number->scale++;
    }
    number->mantissa = whole_of(magnitude + half);
    number->mantissa = value < 0 ? -number->mantissa : number->mantissa;
    *number = trimmed(*number);
    return true;
}

double jui_number_to_double(JuiNumber number) {
    int64_t magnitude = number.mantissa < 0 ? -number.mantissa : number.mantissa;
    double value = 0;
    for (uint32_t place = power_count; place > 0; place--) {
        while (magnitude >= whole_powers[place - 1]) {
            magnitude -= whole_powers[place - 1];
            value += double_powers[place - 1];
        }
    }
    value = number.scale < power_count ? value / double_powers[number.scale] : 0;
    return number.mantissa < 0 ? -value : value;
}
