#include "internal.h"

enum {
    pair_width = 2
};

static bool empty_list(const EvalCall *call, const JuiValue *value) {
    return eval_listed_raw(call, value) && jui_expr_length_raw(call->data, value) == 0;
}

JuiExprStatus eval_required_call(const EvalCall *call, JuiValue *result) {
    JuiValue value;
    eval_argument(call, "value", &value);
    bool empty = eval_missing_raw(&value) || (value.type == jui_type_string && value.text.length == 0) || empty_list(call, &value);
    return eval_validity(call, !empty, result);
}

JuiExprStatus eval_length_call(const EvalCall *call, JuiValue *result) {
    JuiValue value;
    eval_argument(call, "value", &value);
    JuiBytes text = {0, 0};
    uint32_t count = jui_expr_length_raw(call->data, &value);
    bool listed = eval_listed_raw(call, &value);
    if (!listed && !eval_text_raw(call, &value, &text)) {
        return jui_expr_full;
    }
    count = listed ? count : jui_bytes_points(text);
    return eval_validity(call, eval_bounds_hold(call, count), result);
}

JuiExprStatus eval_numeric_call(const EvalCall *call, JuiValue *result) {
    JuiNumber number = {0, 0};
    JuiValue value;
    eval_argument(call, "value", &value);
    if (!eval_number_raw(&value, &number)) {
        return eval_validity(call, false, result);
    }
    return eval_validity(call, eval_bounds_hold(call, jui_number_to_double(number)), result);
}

JuiExprStatus eval_email_call(const EvalCall *call, JuiValue *result) {
    JuiBytes text = {0, 0};
    JuiValue value;
    eval_argument(call, "value", &value);
    if (!eval_text_raw(call, &value, &text)) {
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
