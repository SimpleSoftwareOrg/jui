#include "compute.h"

enum {
    percent_places = 2,
    decimals_most = 6,
    most_arguments = 4
};

static const uint8_t order_marks[] = {
    compute_same, compute_less, compute_more, compute_same | compute_more, compute_same | compute_less
};

static const int64_t most_mantissa = 4611686018427387904;

__attribute__((minsize)) static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

__attribute__((minsize)) static bool within(int64_t mantissa) {
    return mantissa < most_mantissa && mantissa > -most_mantissa;
}

__attribute__((minsize)) static bool multiplied(JuiNumber *left, const JuiNumber *right) {
    left->scale += right->scale;
    bool fits = right->mantissa == 0 || magnitude(left->mantissa) < most_mantissa / magnitude(right->mantissa);
    left->mantissa *= fits ? right->mantissa : 0;
    return fits && left->scale <= jui_data_scale_cap;
}

__attribute__((minsize)) static bool raised(JuiNumber *number, uint32_t scale) {
    uint32_t steps = scale > number->scale ? scale - number->scale : 0;
    number->scale += steps;
    return jui_expr_raised(&number->mantissa, steps);
}

__attribute__((minsize)) bool compute_aligned(JuiNumber *left, JuiNumber *right) {
    return raised(left, right->scale) && raised(right, left->scale);
}

__attribute__((minsize)) bool compute_amount(const JuiValue *value, JuiNumber *number) {
    return value->type != jui_type_bool && eval_number_raw(value, number) && within(number->mantissa);
}

__attribute__((minsize)) bool compute_added(JuiNumber *total, JuiNumber *other) {
    bool fits = compute_aligned(total, other) && within(total->mantissa) && within(other->mantissa);
    total->mantissa += fits ? other->mantissa : 0;
    return fits && within(total->mantissa);
}

__attribute__((minsize)) static bool divided(JuiNumber *left, JuiNumber *right, uint32_t decimals, uint32_t places) {
    right->scale += decimals + places;
    if (right->mantissa == 0 || !compute_aligned(left, right)) {
        return false;
    }
    int64_t size = magnitude(right->mantissa);
    int64_t rest = magnitude(left->mantissa % right->mantissa);
    int64_t step = (left->mantissa ^ right->mantissa) < 0 ? -1 : 1;
    left->mantissa = left->mantissa / right->mantissa + (rest >= size - rest ? step : 0);
    left->scale = decimals;
    return within(left->mantissa);
}

__attribute__((minsize)) static bool calculated(const EvalCall *call, EvalFunction function, JuiNumber *left, JuiNumber *right) {
    uint32_t decimals = 0;
    if (function == eval_multiply) {
        return multiplied(left, right);
    }
    if (function < eval_multiply) {
        right->mantissa = function == eval_subtract ? -right->mantissa : right->mantissa;
        return compute_added(left, right);
    }
    uint32_t places = function == eval_share ? percent_places : 0;
    return eval_decimals(call, 0, &decimals) && decimals <= decimals_most && divided(left, right, decimals, places);
}

__attribute__((minsize)) static void of_two(const EvalCall *call, EvalFunction function, const JuiValue *given, JuiValue *result) {
    JuiNumber left;
    JuiNumber right;
    if (function >= eval_equal) {
        uint32_t found = compute_order(&given[0], &given[1], function == eval_equal);
        result->flag = (found & order_marks[function - eval_equal]) != 0;
        result->type = found == compute_unknown ? jui_type_null : jui_type_bool;
    } else if (compute_amount(&given[0], &left) && compute_amount(&given[1], &right) && calculated(call, function, &left, &right)) {
        result->type = jui_type_number;
        result->number = left;
    }
}

enum { given_then = 1, given_otherwise = 1, given_else, given_entries = 2, given_unknown };

static bool blank(const JuiValue *value) {
    return eval_missing_raw(value) || (value->type == jui_type_string && value->text.length == 0);
}

__attribute__((minsize)) static JuiExprStatus of_value(const EvalCall *call, EvalFunction function, const JuiValue *given, JuiValue *result) {
    JuiBytes word = {0, 0};
    JuiExprStore store = {call->expr, call->data};
    if (function == eval_known) {
        *result = given[blank(&given[0]) ? given_otherwise : 0];
    }
    if (function == eval_known || eval_missing_raw(&given[0])) {
        return jui_expr_ok;
    }
    if (!eval_text_raw(call, &given[0], &word)) {
        return jui_expr_full;
    }
    if (word.length > 0) {
        jui_expr_key_raw(&store, &given[given_entries], &word, result);
    }
    if (eval_missing_raw(result)) {
        *result = given[given_otherwise];
    }
    return jui_expr_ok;
}

__attribute__((minsize)) static uint32_t branch_of(const EvalCall *call, const JuiValue *condition) {
    uint32_t branch = jui_eval_boolean_raw(call->expr, call->data, condition) ? given_then : given_else;
    return eval_missing_raw(condition) ? given_unknown : branch;
}

__attribute__((minsize)) static const char *names_of(EvalFunction function) {
    if (function <= eval_at_most) {
        return function == eval_share ? "part\0whole\0" : "a\0b\0";
    }
    if (function <= eval_largest) {
        return "values\0field\0where\0is\0";
    }
    if (function == eval_choose) {
        return "if\0then\0else\0unknown\0";
    }
    return "value\0otherwise\0from\0";
}

__attribute__((minsize)) static JuiExprStatus answered(const EvalCall *call, EvalFunction function, JuiValue *given, JuiValue *result) {
    if (function <= eval_at_most) {
        of_two(call, function, given, result);
    } else if (function <= eval_largest) {
        compute_list(call, function, given, result);
    } else if (function == eval_choose) {
        *result = given[branch_of(call, &given[0])];
    } else {
        return of_value(call, function, given, result);
    }
    return jui_expr_ok;
}

__attribute__((minsize)) JuiExprStatus eval_compute(const EvalCall *call, EvalFunction function, JuiValue *result) {
    JuiValue given[most_arguments];
    const char *name = names_of(function);
    for (uint32_t i = 0; *name != 0; i++) {
        eval_argument(call, name, &given[i]);
        name += jui_bytes_of(name).length + 1;
    }
    JuiExprStatus status = answered(call, function, given, result);
    result->type = result->type == jui_type_absent ? jui_type_null : result->type;
    return status;
}
