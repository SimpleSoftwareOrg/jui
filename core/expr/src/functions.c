#include <string.h>

#include "format.h"

enum {
    format_number_arguments = 3,
    single_argument = 1,
    grouping_argument = 2
};

static const uint8_t word_true[] = "true";
static const uint8_t word_false[] = "false";

JuiExprStatus jui_expr_text(JuiExpr *expr, JuiValue value, JuiBytes *text) {
    JuiBytes empty = {expr->scratch, 0};
    *text = empty;
    if (value.type == jui_type_string) {
        *text = value.text;
    } else if (value.type == jui_type_bool) {
        text->bytes = value.flag ? word_true : word_false;
        text->length = value.flag ? sizeof word_true - 1 : sizeof word_false - 1;
    } else if (value.type == jui_type_number) {
        NumberStyle style = {value.number.scale, false, true};
        return format_number(expr, value.number, style, text);
    }
    return jui_expr_ok;
}

bool jui_expr_truthy(JuiValue value) {
    switch (value.type) {
    case jui_type_bool: return value.flag;
    case jui_type_number: return value.number.mantissa != 0;
    case jui_type_string: return value.text.length > 0;
    case jui_type_node: return true;
    default: return false;
    }
}

static JuiValue text_value(JuiBytes text) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = jui_type_string;
    value.text = text;
    return value;
}

static JuiExprStatus concat(JuiExpr *expr, const JuiValue *parts, uint32_t count, JuiValue *result) {
    uint32_t start = expr->scratch_used;
    JuiExprStatus status = jui_expr_ok;
    for (uint32_t i = 0; i < count && status == jui_expr_ok; i++) {
        JuiBytes text = {0, 0};
        status = jui_expr_text(expr, parts[i], &text);
        bool written = parts[i].type == jui_type_number;
        if (status == jui_expr_ok && text.length > 0 && !written && !scratch_put(expr, text.bytes, text.length)) {
            status = jui_expr_full;
        }
    }
    JuiBytes joined = {expr->scratch + start, expr->scratch_used - start};
    *result = text_value(joined);
    return status;
}

static bool is_empty(JuiValue value) {
    return value.type == jui_type_absent || value.type == jui_type_null || (value.type == jui_type_string && value.text.length == 0);
}

static JuiValue flag_value(bool flag) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = jui_type_bool;
    value.flag = flag;
    return value;
}

static uint32_t places_of(int32_t wanted) {
    uint32_t places = 0;
    int32_t reached = 0;
    while (places < jui_data_scale_cap && reached < wanted) {
        places++;
        reached++;
    }
    return places;
}

static NumberStyle number_style(const JuiValue *arguments) {
    NumberStyle style = {jui_expr_default_decimals, true, true};
    if (arguments[1].type != jui_type_absent) {
        style.decimals = places_of(jui_expr_integer(arguments[1]));
        style.trim = false;
    }
    if (arguments[grouping_argument].type != jui_type_absent) {
        style.grouping = jui_expr_truthy(arguments[grouping_argument]);
    }
    return style;
}

static JuiExprStatus number_text(JuiExpr *expr, const JuiValue *arguments, JuiValue *result) {
    if (arguments[0].type != jui_type_number) {
        return jui_expr_type_error;
    }
    JuiBytes text = {0, 0};
    JuiExprStatus status = format_number(expr, arguments[0].number, number_style(arguments), &text);
    *result = text_value(text);
    return status;
}

static uint32_t expected_arguments(uint32_t function) {
    return function == jui_function_format_number ? format_number_arguments : single_argument;
}

JuiExprStatus functions_apply(JuiExpr *expr, const JuiExprFrame *frame, JuiValue *result) {
    const JuiValue *arguments = &expr->stack[frame->base];
    if (frame->function == function_concat) {
        return concat(expr, arguments, frame->arguments, result);
    }
    if (frame->function >= jui_function_count || frame->arguments != expected_arguments(frame->function)) {
        return jui_expr_invalid;
    }
    if (frame->function == jui_function_required) {
        *result = flag_value(!is_empty(arguments[0]));
        return jui_expr_ok;
    }
    if (frame->function == jui_function_format_string) {
        return concat(expr, arguments, 1, result);
    }
    return number_text(expr, arguments, result);
}
