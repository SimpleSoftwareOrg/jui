#include <stddef.h>

#include "route.h"

uint32_t jui_eval_function_bit_raw(const uint8_t *bytes, uint32_t length) {
    EvalFunction function = eval_function_of((JuiBytes){bytes, length});
    return function == eval_function_count ? 0 : 1u << eval_place_of(function);
}

JuiExprStatus eval_local(JuiExpr *expr, const JuiData *data, EvalFunction function, const JuiRoute *route) {
    EvalCall call = {expr, data, expr->arguments, route};
    JuiValue value;
    eval_blank(jui_type_null, &value);
    JuiExprStatus status = eval_dispatch(&call, function, &value);
    return status == jui_expr_ok ? jui_expr_answer_raw(expr, &value) : status;
}

JuiExprStatus jui_eval_answer(JuiExpr *expr, const JuiData *data) {
    EvalFunction function = eval_function_of(expr->called);
    if (function == eval_function_count) {
        eval_note_reset("", expr->called);
        bool captured = expr->capture && expr->called_catalog < records_cap_catalog;
        return captured ? jui_expr_answer_raw(expr, &expr->arguments) : jui_expr_unknown_function;
    }
    return eval_local(expr, data, function, NULL);
}

JuiExprStatus eval_explained(JuiExprStatus status) {
    if (status == jui_expr_no_template) {
        eval_note_reset("@index function can only be evaluated inside a collection template iteration scope.", (JuiBytes){0, 0});
    }
    return status;
}

JuiExprStatus eval_start_raw(JuiExpr *expr, const JuiExprInput *input, JuiValue *result) {
    eval_blank(jui_type_absent, result);
    eval_note_clear();
    return jui_expr_start_raw(expr, input);
}

static JuiExprStatus evaluate(JuiExpr *expr, const JuiExprInput *input, JuiValue *result) {
    JuiExprStatus status = eval_start_raw(expr, input, result);
    bool calling = status == jui_expr_ok;
    for (uint32_t i = 0; calling && i <= records_cap_program_ops; i++) {
        status = jui_expr_resume_raw(expr, input, result);
        calling = status == jui_expr_call;
        status = calling ? jui_eval_answer(expr, input->data) : status;
        calling = calling && status == jui_expr_ok;
    }
    return eval_explained(status);
}

JuiExprStatus jui_eval_raw(JuiExpr *expr, const JuiExprInput *input, JuiValue *result) {
    JuiExprStatus status = evaluate(expr, input, result);
    return status == jui_expr_full && jui_expr_forget(expr) ? evaluate(expr, input, result) : status;
}
