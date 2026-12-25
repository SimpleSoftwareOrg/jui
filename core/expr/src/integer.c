#include "format.h"

#include <string.h>

enum {
    integer_limit = INT32_MAX,
    half_base = jui_number_base / 2
};

static int32_t narrowed(int64_t value) {
    if (value >= integer_limit || value <= -integer_limit) {
        return value < 0 ? -integer_limit : integer_limit;
    }
    int32_t result = 0;
    memcpy(&result, &value, sizeof result);
    return result;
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

static const int64_t whole_limit = 9007199254740991;

int64_t jui_expr_whole_raw(const JuiValue *value) {
    if (value->type != jui_type_number || value->number.scale > jui_data_scale_cap) {
        return 0;
    }
    int64_t whole = rounded_whole(value->number);
    whole = whole > whole_limit ? whole_limit : whole;
    return whole < -whole_limit ? -whole_limit : whole;
}

bool jui_expr_held_raw(const JuiValue *value, int64_t most) {
    if (value->type != jui_type_number || value->number.scale > jui_data_scale_cap) {
        return value->type == jui_type_null;
    }
    int64_t whole = rounded_whole(value->number);
    return whole <= most && whole >= -most;
}

int32_t jui_expr_integer_raw(const JuiValue *value) {
    if (value->type == jui_type_bool) {
        return value->flag ? 1 : 0;
    }
    if (value->type != jui_type_number || value->number.scale > jui_data_scale_cap) {
        return 0;
    }
    return narrowed(rounded_whole(value->number));
}

int32_t jui_expr_scaled_raw(const JuiValue *value, uint32_t factor) {
    if (value->type != jui_type_number || value->number.scale > jui_data_scale_cap) {
        return jui_expr_integer_raw(value);
    }
    int64_t limit = INT64_MAX / (factor > 0 ? factor : 1);
    if (value->number.mantissa > limit || value->number.mantissa < -limit) {
        return value->number.mantissa < 0 ? -integer_limit : integer_limit;
    }
    JuiNumber scaled = value->number;
    scaled.mantissa *= factor;
    return narrowed(rounded_whole(scaled));
}
