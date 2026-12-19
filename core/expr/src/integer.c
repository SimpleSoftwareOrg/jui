#include "format.h"

enum {
    integer_limit = INT32_MAX,
    half_base = jui_number_base / 2
};

static const int32_t bit_values[] = {
    1, 2, 4, 8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536, 131072, 262144, 524288, 1048576, 2097152,
    4194304, 8388608, 16777216, 33554432, 67108864, 134217728, 268435456, 536870912, 1073741824,
};

static int32_t narrowed(int64_t value) {
    if (value >= integer_limit || value <= -integer_limit) {
        return value < 0 ? -integer_limit : integer_limit;
    }
    int64_t magnitude = value < 0 ? -value : value;
    int32_t result = 0;
    for (uint32_t bit = 0; bit < sizeof bit_values / sizeof bit_values[0]; bit++) {
        if ((magnitude >> bit & 1) != 0) {
            result += bit_values[bit];
        }
    }
    return value < 0 ? -result : result;
}

static int64_t rounded_whole(JuiNumber number) {
    while (number.scale > 0) {
        int64_t remainder = number.mantissa % jui_number_base;
        number.mantissa /= jui_number_base;
        number.scale--;
        if (number.scale == 0 && (remainder >= half_base || remainder <= -half_base)) {
            number.mantissa += remainder > 0 ? 1 : -1;
        }
    }
    return number.mantissa;
}

int32_t jui_expr_integer(JuiValue value) {
    if (value.type == jui_type_bool) {
        return value.flag ? 1 : 0;
    }
    if (value.type != jui_type_number || value.number.scale > jui_data_scale_cap) {
        return 0;
    }
    return narrowed(rounded_whole(value.number));
}

int32_t jui_expr_scaled(JuiValue value, uint32_t factor) {
    if (value.type != jui_type_number || value.number.scale > jui_data_scale_cap) {
        return jui_expr_integer(value);
    }
    int64_t limit = INT64_MAX / (factor > 0 ? factor : 1);
    if (value.number.mantissa > limit || value.number.mantissa < -limit) {
        return value.number.mantissa < 0 ? -integer_limit : integer_limit;
    }
    value.number.mantissa *= factor;
    return narrowed(rounded_whole(value.number));
}
