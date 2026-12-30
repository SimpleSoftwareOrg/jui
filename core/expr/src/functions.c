#include "format.h"

static const uint8_t word_true[] = "true";
static const uint8_t word_false[] = "false";

JuiExprStatus jui_expr_text_raw(JuiExpr *expr, const JuiValue *value, JuiBytes *text) {
    JuiBytes empty = {expr->scratch, 0};
    *text = empty;
    if (value->type == jui_type_string) {
        *text = value->text;
    } else if (value->type == jui_type_bool) {
        text->bytes = value->flag ? word_true : word_false;
        text->length = value->flag ? sizeof word_true - 1 : sizeof word_false - 1;
    } else if (value->type == jui_type_number) {
        JuiNumberStyle style = {value->number.scale, false, true, false};
        return jui_expr_format(expr, value->number, style, text);
    }
    return jui_expr_ok;
}

bool jui_expr_truthy_raw(const JuiValue *value) {
    switch (value->type) {
    case jui_type_bool: return value->flag;
    case jui_type_number: return value->number.mantissa != 0;
    case jui_type_string: return value->text.length > 0;
    case jui_type_absent:
    case jui_type_null: return false;
    default: return true;
    }
}

static JuiExprStatus append(JuiExpr *expr, const JuiData *data, const JuiValue *part) {
    JuiBytes text = {0, 0};
    if (jui_expr_composite_raw(data, part)) {
        return jui_expr_stringify_raw(expr, data, part, &text);
    }
    JuiExprStatus status = jui_expr_text_raw(expr, part, &text);
    if (status != jui_expr_ok || part->type == jui_type_number || text.length == 0) {
        return status;
    }
    return scratch_put(expr, text.bytes, text.length) ? jui_expr_ok : jui_expr_full;
}

JuiExprStatus functions_concat(JuiExpr *expr, const JuiData *data, uint32_t count, JuiValue *result) {
    if (count > expr->stack_used) {
        return jui_expr_invalid;
    }
    uint32_t start = expr->scratch_used;
    uint32_t first = jui_expr_member_cap - 1 - (expr->stack_used - count);
    JuiExprStatus status = jui_expr_ok;
    bool whole = count == 1 && expr->members[first].type == jui_type_string;
    for (uint32_t i = 0; !whole && i < count && status == jui_expr_ok; i++) {
        status = append(expr, data, &expr->members[first - i]);
    }
    expr->stack_used -= count;
    JuiBytes joined = {expr->scratch + start, expr->scratch_used - start};
    value_blank(jui_type_string, result);
    result->text = whole ? expr->members[first].text : joined;
    return status;
}
