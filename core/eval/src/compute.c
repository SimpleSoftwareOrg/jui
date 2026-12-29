#include "compute.h"

enum {
    percent_whole = 100,
    decimals_most = 6
};

static int64_t magnitude(int64_t value) {
    return value < 0 ? -value : value;
}

static bool scaled(JuiNumber *number, int64_t factor) {
    bool fits = factor == 0 || magnitude(number->mantissa) <= INT64_MAX / magnitude(factor);
    number->mantissa *= fits ? factor : 0;
    return fits;
}

static bool grown(JuiNumber *number, uint32_t places) {
    bool fits = true;
    for (uint32_t i = 0; fits && i < places; i++) {
        fits = scaled(number, jui_number_base);
        number->scale++;
    }
    return fits;
}

bool compute_aligned(JuiNumber *left, JuiNumber *right) {
    uint32_t scale = left->scale > right->scale ? left->scale : right->scale;
    return grown(left, scale - left->scale) && grown(right, scale - right->scale);
}

bool compute_amount(const JuiValue *value, JuiNumber *number) {
    bool readable = value->type == jui_type_number || value->type == jui_type_string;
    return readable && eval_number_raw(value, number) && number->mantissa != INT64_MIN;
}

bool compute_added(JuiNumber *total, JuiNumber other) {
    if (!compute_aligned(total, &other)) {
        return false;
    }
    bool negative = other.mantissa < 0;
    int64_t room = negative ? -INT64_MAX - other.mantissa : INT64_MAX - other.mantissa;
    bool fits = negative ? total->mantissa >= room : total->mantissa <= room;
    total->mantissa += fits ? other.mantissa : 0;
    return fits;
}

static bool multiplied(JuiNumber *left, const JuiNumber *right) {
    left->scale += right->scale;
    return left->scale <= jui_data_scale_cap && scaled(left, right->mantissa);
}

static bool divided(JuiNumber *left, JuiNumber *right, uint32_t decimals) {
    uint32_t above = left->scale;
    uint32_t below = right->scale + decimals;
    uint32_t common = above < below ? above : below;
    if (right->mantissa == 0 || !grown(left, below - common) || !grown(right, above - common)) {
        return false;
    }
    int64_t size = magnitude(right->mantissa);
    int64_t rest = magnitude(left->mantissa % right->mantissa);
    int64_t step = (left->mantissa < 0) == (right->mantissa < 0) ? 1 : -1;
    left->mantissa = left->mantissa / right->mantissa + (rest >= size - rest ? step : 0);
    left->scale = decimals;
    return true;
}

static bool quotient(const EvalCall *call, bool share, JuiNumber *left, JuiNumber *right) {
    uint32_t decimals = 0;
    bool fine = eval_decimals(call, 0, &decimals) && decimals <= decimals_most;
    return fine && (!share || scaled(left, percent_whole)) && divided(left, right, decimals);
}

static bool calculated(const EvalCall *call, EvalFunction function, JuiNumber *left, JuiNumber *right) {
    if (function == eval_multiply) {
        return multiplied(left, right);
    }
    if (function > eval_multiply) {
        return quotient(call, function == eval_share, left, right);
    }
    right->mantissa = function == eval_subtract ? -right->mantissa : right->mantissa;
    return compute_added(left, *right);
}

static void calculate(const EvalCall *call, EvalFunction function, JuiValue *result) {
    JuiNumber left = {0, 0};
    JuiNumber right = {0, 0};
    JuiValue first;
    JuiValue second;
    eval_argument(call, function == eval_share ? "part" : "a", &first);
    eval_argument(call, function == eval_share ? "whole" : "b", &second);
    if (compute_amount(&first, &left) && compute_amount(&second, &right) && calculated(call, function, &left, &right)) {
        eval_blank(jui_type_number, result);
        result->number = left;
    }
}

static bool nothing(const JuiValue *value) {
    return eval_missing_raw(value) || (value->type == jui_type_string && value->text.length == 0);
}

static void choose(const EvalCall *call, JuiValue *result) {
    JuiValue condition;
    eval_argument(call, "if", &condition);
    const char *branch = jui_eval_boolean_raw(call->expr, call->data, &condition) ? "then" : "else";
    eval_argument(call, eval_missing_raw(&condition) ? "unknown" : branch, result);
}

static JuiExprStatus pick(const EvalCall *call, JuiValue *result) {
    JuiValue value;
    JuiValue from;
    JuiBytes word = {0, 0};
    JuiExprStore store = {call->expr, call->data};
    eval_argument(call, "value", &value);
    eval_argument(call, "from", &from);
    if (!eval_missing_raw(&value) && !eval_text_raw(call, &value, &word)) {
        return jui_expr_full;
    }
    if (word.length > 0) {
        jui_expr_key_raw(&store, &from, &word, result);
    }
    if (eval_missing_raw(result) && !eval_missing_raw(&value)) {
        eval_argument(call, "otherwise", result);
    }
    return jui_expr_ok;
}

static void known(const EvalCall *call, JuiValue *result) {
    eval_argument(call, "value", result);
    if (nothing(result)) {
        eval_argument(call, "otherwise", result);
    }
}

JuiExprStatus eval_compute(const EvalCall *call, EvalFunction function, JuiValue *result) {
    if (function <= eval_share) {
        calculate(call, function, result);
    } else if (function <= eval_at_most) {
        compute_compare(call, function, result);
    } else if (function <= eval_count) {
        compute_list(call, function, result);
    } else if (function == eval_choose) {
        choose(call, result);
    } else if (function == eval_known) {
        known(call, result);
    } else {
        return pick(call, result);
    }
    return jui_expr_ok;
}
