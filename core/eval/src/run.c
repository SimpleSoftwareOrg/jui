#include <stddef.h>

#include "route.h"

enum {
    reason_cap = 192
};

static const char *const function_names[] = {
    "required", "regex",          "length",     "numeric", "email",   "formatString", "formatNumber",
    "formatCurrency", "formatDate", "pluralize", "openUrl", "and", "or", "not",
};

static uint8_t reason_text[reason_cap];
static JuiBytes reason = {reason_text, 0};

JuiBytes jui_eval_reason(void) {
    return reason;
}

static void note(const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length && reason.length < reason_cap; i++) {
        reason_text[reason.length] = bytes[i];
        reason.length++;
    }
}

static void note_text(const char *text) {
    for (uint32_t i = 0; text[i] != 0 && reason.length < reason_cap; i++) {
        reason_text[reason.length] = (uint8_t)text[i];
        reason.length++;
    }
}

void eval_note_reset(const char *text, JuiBytes detail) {
    reason.length = 0;
    note_text(text);
    note(detail.bytes, detail.length);
}

JuiExprStatus eval_fail(const char *text, JuiBytes detail) {
    eval_note_reset(text, detail);
    return jui_expr_type_error;
}

EvalFunction eval_function_of(JuiBytes name) {
    for (EvalFunction function = eval_required; function < eval_function_count; function++) {
        if (eval_same(name, function_names[function])) {
            return function;
        }
    }
    return eval_function_count;
}

static JuiExprStatus checked(const EvalCall *call, EvalFunction function, JuiValue *result) {
    switch (function) {
    case eval_required: return eval_required_call(call, result);
    case eval_regex: return eval_regex_call(call, result);
    case eval_length: return eval_length_call(call, result);
    case eval_numeric: return eval_numeric_call(call, result);
    default: return eval_email_call(call, result);
    }
}

static JuiExprStatus dispatch(const EvalCall *call, EvalFunction function, JuiValue *result) {
    if (function <= eval_email) {
        return checked(call, function, result);
    }
    if (function >= eval_and) {
        return eval_logic(call, function, result);
    }
    switch (function) {
    case eval_format_number: return eval_format_number_call(call, result);
    case eval_format_currency: return eval_format_currency_call(call, result);
    case eval_format_date: return eval_format_date_call(call, result);
    case eval_pluralize: return eval_pluralize_call(call, result);
    case eval_open_url: return eval_open_url_call(call, result);
    default: return eval_format_text(call, result);
    }
}

uint32_t jui_eval_function_bit(JuiBytes name) {
    EvalFunction function = eval_function_of(name);
    return function == eval_function_count ? 0 : 1u << function;
}

JuiExprStatus eval_local(JuiExpr *expr, const JuiData *data, EvalFunction function, const JuiRoute *route) {
    EvalCall call = {expr, data, expr->arguments, route};
    JuiValue value = eval_blank(jui_type_null);
    JuiExprStatus status = dispatch(&call, function, &value);
    return status == jui_expr_ok ? jui_expr_answer(expr, value) : status;
}

JuiExprStatus jui_eval_answer(JuiExpr *expr, const JuiData *data) {
    EvalFunction function = eval_function_of(expr->called);
    if (function == eval_function_count) {
        reason.length = 0;
        note(expr->called.bytes, expr->called.length);
        bool captured = expr->capture && expr->called_catalog < records_cap_catalog;
        return captured ? jui_expr_answer(expr, expr->arguments) : jui_expr_unknown_function;
    }
    return eval_local(expr, data, function, NULL);
}

JuiExprStatus eval_explained(JuiExprStatus status) {
    if (status == jui_expr_no_template) {
        reason.length = 0;
        note_text("@index function can only be evaluated inside a collection template iteration scope.");
    }
    return status;
}

JuiExprStatus eval_start(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    *result = eval_blank(jui_type_absent);
    reason.length = 0;
    return jui_expr_start(expr, input);
}

JuiExprStatus jui_eval(JuiExpr *expr, JuiExprInput input, JuiValue *result) {
    JuiExprStatus status = eval_start(expr, input, result);
    bool calling = status == jui_expr_ok;
    for (uint32_t i = 0; calling && i <= records_cap_program_ops; i++) {
        status = jui_expr_resume(expr, input, result);
        calling = status == jui_expr_call;
        status = calling ? jui_eval_answer(expr, input.data) : status;
        calling = calling && status == jui_expr_ok;
    }
    return eval_explained(status);
}
