#include <string.h>

#include "internal.h"
#include "rt/conv.h"

enum {
    pair_width = 2
};

static const uint8_t word_true[] = "true";
static const uint8_t word_false[] = "false";

__attribute__((noinline)) void eval_blank(JuiType type, JuiValue *value) {
    memset(value, 0, sizeof *value);
    value->type = type;
    value->node = jui_data_none;
}

void eval_flag(bool flag, JuiValue *value) {
    eval_blank(jui_type_bool, value);
    value->flag = flag;
}

void eval_string(const char *text, JuiValue *value) {
    eval_blank(jui_type_string, value);
    value->text = jui_bytes_of(text);
}

bool eval_missing_raw(const JuiValue *value) {
    return value->type == jui_type_absent || value->type == jui_type_null;
}

bool eval_listed_raw(const EvalCall *call, const JuiValue *value) {
    return value->type == jui_type_list || (value->type == jui_type_node && jui_data_kind(call->data, value->node) == jui_kind_array);
}

void eval_argument(const EvalCall *call, const char *key, JuiValue *value) {
    JuiBytes field = jui_bytes_of(key);
    JuiExprStore store = {call->expr, call->data};
    jui_expr_key_raw(&store, &call->arguments, &field, value);
}

__attribute__((minsize)) JuiExprStatus eval_object(const EvalCall *call, const EvalMember *members, uint32_t count, JuiValue *result) {
    JuiExpr *expr = call->expr;
    if (count * pair_width > jui_expr_room(expr)) {
        return jui_expr_full;
    }
    eval_blank(jui_type_object, result);
    result->first = conv_low_u16(expr->member_used);
    result->count = conv_low_u16(count * pair_width);
    for (uint32_t i = 0; i < count; i++) {
        eval_string(members[i].key, &expr->members[expr->member_used]);
        expr->members[expr->member_used + 1] = members[i].value;
        expr->member_used += pair_width;
    }
    return jui_expr_ok;
}

__attribute__((minsize)) JuiExprStatus eval_extend(const EvalCall *call, JuiValue *object, const char *key, const char *text) {
    JuiExpr *expr = call->expr;
    if (object->first + object->count != expr->member_used || jui_expr_room(expr) < pair_width) {
        return jui_expr_full;
    }
    eval_string(key, &expr->members[expr->member_used]);
    eval_string(text, &expr->members[expr->member_used + 1]);
    expr->member_used += pair_width;
    object->count += pair_width;
    return jui_expr_ok;
}

__attribute__((minsize)) JuiExprStatus eval_validity(const EvalCall *call, bool valid, JuiValue *result) {
    EvalMember member = {"valid", {0}};
    eval_flag(valid, &member.value);
    return eval_object(call, &member, 1, result);
}

bool eval_put(JuiExpr *expr, const uint8_t *bytes, uint32_t length) {
    if (length > jui_expr_scratch_bytes - expr->scratch_used) {
        return false;
    }
    if (length > 0) {
        memcpy(expr->scratch + expr->scratch_used, bytes, length);
    }
    expr->scratch_used += length;
    return true;
}

__attribute__((minsize)) bool eval_put_text(JuiExpr *expr, const char *text) {
    JuiBytes bytes = jui_bytes_of(text);
    return eval_put(expr, bytes.bytes, bytes.length);
}

void eval_since(const JuiExpr *expr, uint32_t start, JuiValue *value) {
    eval_blank(jui_type_string, value);
    value->text.bytes = expr->scratch + start;
    value->text.length = expr->scratch_used - start;
}

bool eval_text_raw(const EvalCall *call, const JuiValue *value, JuiBytes *text) {
    text->bytes = word_false;
    text->length = 0;
    if (value->type == jui_type_bool) {
        text->bytes = value->flag ? word_true : word_false;
        text->length = value->flag ? sizeof word_true - 1 : sizeof word_false - 1;
        return true;
    }
    if (value->type == jui_type_string || value->type == jui_type_number) {
        return jui_expr_text_raw(call->expr, value, text) == jui_expr_ok;
    }
    return !jui_expr_composite_raw(call->data, value) || jui_expr_stringify_raw(call->expr, call->data, value, text) == jui_expr_ok;
}

bool eval_number_raw(const JuiValue *value, JuiNumber *number) {
    number->mantissa = 0;
    number->scale = 0;
    if (value->type == jui_type_number) {
        *number = value->number;
        return value->number.scale <= jui_data_scale_cap;
    }
    if (value->type == jui_type_bool) {
        number->mantissa = value->flag ? 1 : 0;
        return true;
    }
    return value->type == jui_type_string && eval_parse_number(value->text, number);
}

static bool validity(const JuiExpr *expr, const JuiData *data, const JuiValue *value) {
    JuiBytes field = jui_bytes_of("valid");
    JuiExprStore store = {expr, data};
    JuiValue valid;
    jui_expr_key_raw(&store, value, &field, &valid);
    return valid.type == jui_type_bool && valid.flag;
}

bool jui_eval_boolean_raw(const JuiExpr *expr, const JuiData *data, const JuiValue *value) {
    switch (value->type) {
    case jui_type_bool: return value->flag;
    case jui_type_number: return value->number.mantissa != 0;
    case jui_type_string: return eval_same_folded(value->text, "true");
    case jui_type_object:
    case jui_type_node: return validity(expr, data, value);
    default: return false;
    }
}
