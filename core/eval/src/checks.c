#include "internal.h"
#include "core/regex/regex.h"

enum {
    pair_width = 2
};

static const char *const regex_reasons[] = {
    "", "", "Invalid or unsafe regex pattern (UNSUPPORTED_SYNTAX)", "Invalid or unsafe regex pattern (PATTERN_TOO_LONG)",
    "Invalid or unsafe regex pattern (NESTED_QUANTIFIER)", "Invalid or unsafe regex pattern (OVERLAPPING_ALTERNATION)",
    "Invalid or unsafe regex pattern (ADJACENT_OVERLAP)",
};

static bool empty_list(const EvalCall *call, JuiValue value) {
    return eval_listed(call, value) && jui_expr_length(call->data, value) == 0;
}

JuiExprStatus eval_required_call(const EvalCall *call, JuiValue *result) {
    JuiValue value = eval_argument(call, "value");
    bool empty = eval_missing(value) || (value.type == jui_type_string && value.text.length == 0) || empty_list(call, value);
    return eval_validity(call, !empty, result);
}

JuiExprStatus eval_regex_call(const EvalCall *call, JuiValue *result) {
    JuiBytes pattern = {0, 0};
    JuiBytes value = {0, 0};
    if (!eval_text(call, eval_argument(call, "pattern"), &pattern) || !eval_text(call, eval_argument(call, "value"), &value)) {
        return jui_expr_full;
    }
    JuiRegexVerdict verdict = jui_regex_test(pattern, value);
    if (verdict != jui_regex_found && verdict != jui_regex_missing) {
        return eval_fail(regex_reasons[verdict], pattern);
    }
    return eval_validity(call, verdict == jui_regex_found, result);
}

JuiExprStatus eval_length_call(const EvalCall *call, JuiValue *result) {
    JuiValue value = eval_argument(call, "value");
    JuiBytes text = {0, 0};
    uint32_t count = jui_expr_length(call->data, value);
    bool listed = eval_listed(call, value);
    if (!listed && !eval_text(call, value, &text)) {
        return jui_expr_full;
    }
    count = listed ? count : jui_bytes_points(text);
    return eval_validity(call, eval_bounds_hold(call, count), result);
}

JuiExprStatus eval_numeric_call(const EvalCall *call, JuiValue *result) {
    JuiNumber number = {0, 0};
    if (!eval_number(eval_argument(call, "value"), &number)) {
        return eval_validity(call, false, result);
    }
    return eval_validity(call, eval_bounds_hold(call, jui_number_to_double(number)), result);
}

JuiExprStatus eval_email_call(const EvalCall *call, JuiValue *result) {
    JuiBytes text = {0, 0};
    if (!eval_text(call, eval_argument(call, "value"), &text)) {
        return jui_expr_full;
    }
    if (eval_email_valid(text)) {
        return eval_validity(call, true, result);
    }
    static const char *const details[] = {"code", "INVALID_EMAIL", "message",
                                          "Please enter a valid email address (e.g. user@example.com).", "severity", "error"};
    JuiExprStatus status = eval_validity(call, false, result);
    for (uint32_t i = 0; status == jui_expr_ok && i + 1 < sizeof details / sizeof details[0]; i += pair_width) {
        status = eval_extend(call, result, details[i], details[i + 1]);
    }
    return status;
}
