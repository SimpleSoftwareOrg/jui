#include "compute.h"

enum {
    percent_places = 2,
    decimals_most = 6
};

static const uint8_t order_marks[] = {
    compute_same, compute_less, compute_more, compute_same | compute_more, compute_same | compute_less
};

static const int64_t most_mantissa = 4611686018427387904;

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static bool within(int64_t mantissa) {
    return mantissa < most_mantissa && mantissa > -most_mantissa;
}

static bool multiplied(JuiNumber *left, const JuiNumber *right) {
    left->scale += right->scale;
    bool fits = right->mantissa == 0 || magnitude(left->mantissa) < most_mantissa / magnitude(right->mantissa);
    left->mantissa *= fits ? right->mantissa : 0;
    return fits && left->scale <= jui_data_scale_cap;
}

static bool raised(JuiNumber *number, uint32_t scale) {
    uint32_t steps = scale > number->scale ? scale - number->scale : 0;
    number->scale += steps;
    return jui_expr_raised(&number->mantissa, steps);
}

bool compute_aligned(JuiNumber *left, JuiNumber *right) {
    return raised(left, right->scale) && raised(right, left->scale);
}

bool compute_amount(const JuiValue *value, JuiNumber *number) {
    return value->type != jui_type_bool && eval_number_raw(value, number) && within(number->mantissa);
}

bool compute_added(JuiNumber *total, JuiNumber *other) {
    bool fits = compute_aligned(total, other) && within(total->mantissa) && within(other->mantissa);
    total->mantissa += fits ? other->mantissa : 0;
    return fits;
}

static bool divided(JuiNumber *left, JuiNumber *right, uint32_t decimals, uint32_t places) {
    right->scale += decimals + places;
    if (right->mantissa == 0 || !compute_aligned(left, right)) {
        return false;
    }
    int64_t size = magnitude(right->mantissa);
    int64_t rest = magnitude(left->mantissa % right->mantissa);
    int64_t step = (left->mantissa ^ right->mantissa) < 0 ? -1 : 1;
    left->mantissa = left->mantissa / right->mantissa + (rest >= size - rest ? step : 0);
    left->scale = decimals;
    return true;
}

static bool calculated(const EvalCall *call, EvalFunction function, JuiNumber *left, JuiNumber *right) {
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

static void of_two(const EvalCall *call, EvalFunction function, JuiValue *result) {
    JuiNumber left;
    JuiNumber right;
    JuiValue first;
    JuiValue second;
    eval_argument(call, function == eval_share ? "part" : "a", &first);
    eval_argument(call, function == eval_share ? "whole" : "b", &second);
    if (function >= eval_equal) {
        uint32_t found = compute_order(&first, &second, function == eval_equal);
        eval_flag((found & order_marks[function - eval_equal]) != 0, result);
        result->type = found == compute_unknown ? jui_type_null : jui_type_bool;
    } else if (compute_amount(&first, &left) && compute_amount(&second, &right) && calculated(call, function, &left, &right)) {
        result->type = jui_type_number;
        result->number = left;
    }
}

static const char *branch_of(const EvalCall *call) {
    JuiValue condition;
    eval_argument(call, "if", &condition);
    const char *branch = jui_eval_boolean_raw(call->expr, call->data, &condition) ? "then" : "else";
    return eval_missing_raw(&condition) ? "unknown" : branch;
}

static JuiExprStatus of_value(const EvalCall *call, EvalFunction function, JuiValue *result) {
    JuiValue from;
    JuiBytes word = {0, 0};
    JuiExprStore store = {call->expr, call->data};
    eval_argument(call, "value", result);
    if (function == eval_pick) {
        eval_argument(call, "from", &from);
        if (eval_missing_raw(result)) {
            return jui_expr_ok;
        }
        if (!eval_text_raw(call, result, &word)) {
            return jui_expr_full;
        }
        eval_blank(jui_type_null, result);
        if (word.length > 0) {
            jui_expr_key_raw(&store, &from, &word, result);
        }
    }
    bool empty = function == eval_known && result->type == jui_type_string && result->text.length == 0;
    if (empty || eval_missing_raw(result)) {
        eval_argument(call, "otherwise", result);
    }
    return jui_expr_ok;
}

JuiExprStatus eval_compute(const EvalCall *call, EvalFunction function, JuiValue *result) {
    if (function <= eval_at_most) {
        of_two(call, function, result);
    } else if (function <= eval_join) {
        compute_list(call, function, result);
    } else if (function == eval_choose) {
        eval_argument(call, branch_of(call), result);
    } else if (function == eval_between) {
        eval_between_call(call, result);
    } else {
        return of_value(call, function, result);
    }
    return jui_expr_ok;
}
