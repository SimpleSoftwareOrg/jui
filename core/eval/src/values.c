#include <string.h>

#include "internal.h"

enum {
    word_cap = 256,
    pair_width = 2,
    tail_mask = 0xC0,
    tail_mark = 0x80
};

static const uint8_t word_true[] = "true";
static const uint8_t word_false[] = "false";

static JuiBytes bytes_of(const char *text) {
    JuiBytes bytes = {(const uint8_t *)text, 0};
    while (bytes.length < word_cap && text[bytes.length] != 0) {
        bytes.length++;
    }
    return bytes;
}

bool eval_same(JuiBytes text, const char *word) {
    JuiBytes other = bytes_of(word);
    return text.length == other.length && (other.length == 0 || memcmp(text.bytes, other.bytes, other.length) == 0);
}

JuiValue eval_blank(JuiType type) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = type;
    value.node = jui_data_none;
    return value;
}

JuiValue eval_flag(bool flag) {
    JuiValue value = eval_blank(jui_type_bool);
    value.flag = flag;
    return value;
}

JuiValue eval_string(const char *text) {
    JuiValue value = eval_blank(jui_type_string);
    value.text = bytes_of(text);
    return value;
}

bool eval_missing(JuiValue value) {
    return value.type == jui_type_absent || value.type == jui_type_null;
}

bool eval_listed(const EvalCall *call, JuiValue value) {
    return value.type == jui_type_list || (value.type == jui_type_node && jui_data_kind(call->data, value.node) == jui_kind_array);
}

JuiValue eval_argument(const EvalCall *call, const char *key) {
    return jui_expr_key(call->expr, call->data, call->arguments, bytes_of(key));
}

JuiExprStatus eval_object(const EvalCall *call, const EvalMember *members, uint32_t count, JuiValue *result) {
    JuiExpr *expr = call->expr;
    if (count * pair_width > jui_expr_member_cap - expr->member_used) {
        return jui_expr_full;
    }
    *result = eval_blank(jui_type_object);
    result->first = expr->member_used;
    result->count = count * pair_width;
    for (uint32_t i = 0; i < count; i++) {
        expr->members[expr->member_used] = eval_string(members[i].key);
        expr->members[expr->member_used + 1] = members[i].value;
        expr->member_used += pair_width;
    }
    return jui_expr_ok;
}

JuiExprStatus eval_extend(const EvalCall *call, JuiValue *object, const char *key, const char *text) {
    JuiExpr *expr = call->expr;
    if (object->first + object->count != expr->member_used || expr->member_used + pair_width > jui_expr_member_cap) {
        return jui_expr_full;
    }
    expr->members[expr->member_used] = eval_string(key);
    expr->members[expr->member_used + 1] = eval_string(text);
    expr->member_used += pair_width;
    object->count += pair_width;
    return jui_expr_ok;
}

JuiExprStatus eval_validity(const EvalCall *call, bool valid, JuiValue *result) {
    EvalMember member = {"valid", eval_flag(valid)};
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

bool eval_put_text(JuiExpr *expr, const char *text) {
    JuiBytes bytes = bytes_of(text);
    return eval_put(expr, bytes.bytes, bytes.length);
}

JuiValue eval_since(const JuiExpr *expr, uint32_t start) {
    JuiValue value = eval_blank(jui_type_string);
    value.text.bytes = expr->scratch + start;
    value.text.length = expr->scratch_used - start;
    return value;
}

bool eval_text(const EvalCall *call, JuiValue value, JuiBytes *text) {
    text->bytes = word_false;
    text->length = 0;
    if (value.type == jui_type_bool) {
        text->bytes = value.flag ? word_true : word_false;
        text->length = value.flag ? sizeof word_true - 1 : sizeof word_false - 1;
        return true;
    }
    if (value.type == jui_type_string || value.type == jui_type_number) {
        return jui_expr_text(call->expr, value, text) == jui_expr_ok;
    }
    return !jui_expr_composite(call->data, value) || jui_expr_stringify(call->expr, call->data, value, text) == jui_expr_ok;
}

uint32_t eval_points(JuiBytes text) {
    uint32_t points = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        points += (text.bytes[i] & tail_mask) != tail_mark ? 1 : 0;
    }
    return points;
}
