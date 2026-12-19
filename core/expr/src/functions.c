#include <string.h>

#include "format.h"

enum {
    pair_width = 2
};

static const uint8_t word_true[] = "true";
static const uint8_t word_false[] = "false";
static const uint8_t name_format_string[] = "formatString";
static const uint8_t name_format_number[] = "formatNumber";
static const uint8_t name_required[] = "required";
static const uint8_t key_value[] = "value";
static const uint8_t key_decimals[] = "decimals";
static const uint8_t key_grouping[] = "grouping";

static bool same(JuiBytes text, const uint8_t *word, uint32_t size) {
    return text.length + 1 == size && memcmp(text.bytes, word, text.length) == 0;
}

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
    case jui_type_absent:
    case jui_type_null: return false;
    default: return true;
    }
}

static JuiValue text_value(JuiBytes text) {
    JuiValue value = value_blank(jui_type_string);
    value.text = text;
    return value;
}

static JuiExprStatus append(JuiExpr *expr, const JuiData *data, JuiValue part) {
    JuiBytes text = {0, 0};
    if (jui_expr_composite(data, part)) {
        return jui_expr_stringify(expr, data, part, &text);
    }
    JuiExprStatus status = jui_expr_text(expr, part, &text);
    if (status != jui_expr_ok || part.type == jui_type_number || text.length == 0) {
        return status;
    }
    return scratch_put(expr, text.bytes, text.length) ? jui_expr_ok : jui_expr_full;
}

JuiExprStatus functions_concat(JuiExpr *expr, const JuiData *data, uint32_t count, JuiValue *result) {
    if (count > expr->stack_used) {
        return jui_expr_invalid;
    }
    uint32_t start = expr->scratch_used;
    uint32_t base = expr->stack_used - count;
    JuiExprStatus status = jui_expr_ok;
    for (uint32_t i = 0; i < count && status == jui_expr_ok; i++) {
        status = append(expr, data, expr->stack[base + i]);
    }
    expr->stack_used = base;
    JuiBytes joined = {expr->scratch + start, expr->scratch_used - start};
    *result = text_value(joined);
    return status;
}

static JuiValue argument(const JuiExpr *expr, JuiValue arguments, const uint8_t *key, uint32_t size) {
    for (uint32_t i = 0; arguments.type == jui_type_object && i + 1 < arguments.count; i += pair_width) {
        const JuiValue *name = &expr->members[arguments.first + i];
        if (name->type == jui_type_string && same(name->text, key, size)) {
            return expr->members[arguments.first + i + 1];
        }
    }
    return value_blank(jui_type_absent);
}

static bool is_empty(JuiValue value) {
    return value.type == jui_type_absent || value.type == jui_type_null || (value.type == jui_type_string && value.text.length == 0);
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

static JuiExprStatus number_text(JuiExpr *expr, JuiValue arguments, JuiValue *result) {
    JuiValue number = argument(expr, arguments, key_value, sizeof key_value);
    JuiValue decimals = argument(expr, arguments, key_decimals, sizeof key_decimals);
    JuiValue grouping = argument(expr, arguments, key_grouping, sizeof key_grouping);
    NumberStyle style = {jui_expr_default_decimals, true, true};
    if (number.type != jui_type_number) {
        return jui_expr_type_error;
    }
    if (decimals.type != jui_type_absent) {
        style.decimals = places_of(jui_expr_integer(decimals));
        style.trim = false;
    }
    style.grouping = grouping.type == jui_type_absent || jui_expr_truthy(grouping);
    JuiBytes text = {0, 0};
    JuiExprStatus status = format_number(expr, number.number, style, &text);
    *result = text_value(text);
    return status;
}

static JuiExprStatus string_text(JuiExpr *expr, JuiValue arguments, JuiValue *result) {
    JuiBytes text = {0, 0};
    uint32_t start = expr->scratch_used;
    JuiExprStatus status = append(expr, NULL, argument(expr, arguments, key_value, sizeof key_value));
    text.bytes = expr->scratch + start;
    text.length = expr->scratch_used - start;
    *result = text_value(text);
    return status;
}

JuiExprStatus functions_call(JuiExpr *expr, JuiBytes name, JuiValue arguments, JuiValue *result) {
    if (same(name, name_required, sizeof name_required)) {
        *result = value_blank(jui_type_bool);
        result->flag = !is_empty(argument(expr, arguments, key_value, sizeof key_value));
        return jui_expr_ok;
    }
    if (same(name, name_format_number, sizeof name_format_number)) {
        return number_text(expr, arguments, result);
    }
    if (same(name, name_format_string, sizeof name_format_string)) {
        return string_text(expr, arguments, result);
    }
    return jui_expr_unknown_function;
}
