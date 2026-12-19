#include "internal.h"

enum {
    case_bit = 0x20,
    control_last = 0x20,
    least_values = 2,
    least_domain = 2
};

static bool letter(uint8_t byte) {
    uint8_t lower = byte | case_bit;
    return lower >= 'a' && lower <= 'z';
}

static bool alphanumeric(uint8_t byte) {
    return letter(byte) || (byte >= '0' && byte <= '9');
}

static bool word_true(JuiBytes text) {
    static const uint8_t word[] = "true";
    bool same = text.length == sizeof word - 1;
    for (uint32_t i = 0; same && i < text.length; i++) {
        same = (text.bytes[i] | case_bit) == word[i];
    }
    return same;
}

static bool validity(const JuiExpr *expr, const JuiData *data, JuiValue value) {
    static const uint8_t key[] = "valid";
    JuiBytes name = {key, sizeof key - 1};
    JuiValue valid = jui_expr_key(expr, data, value, name);
    return valid.type == jui_type_bool && valid.flag;
}

bool jui_eval_boolean(const JuiExpr *expr, const JuiData *data, JuiValue value) {
    switch (value.type) {
    case jui_type_bool: return value.flag;
    case jui_type_number: return value.number.mantissa != 0;
    case jui_type_string: return word_true(value.text);
    case jui_type_object:
    case jui_type_node: return validity(expr, data, value);
    default: return false;
    }
}

static JuiExprStatus joined(const EvalCall *call, bool every, JuiValue *result) {
    JuiValue values = eval_argument(call, "values");
    uint32_t count = eval_listed(call, values) ? jui_expr_length(call->data, values) : 0;
    JuiBytes none = {0, 0};
    if (count < least_values) {
        return eval_fail(every ? "AndFunction requires at least 2 values" : "OrFunction requires at least 2 values", none);
    }
    bool found = every;
    for (uint32_t i = 0; i < count && found == every; i++) {
        found = jui_eval_boolean(call->expr, call->data, jui_expr_item(call->expr, call->data, values, i));
    }
    *result = eval_flag(found);
    return jui_expr_ok;
}

JuiExprStatus eval_logic(const EvalCall *call, EvalFunction function, JuiValue *result) {
    if (function == eval_not) {
        *result = eval_flag(!jui_eval_boolean(call->expr, call->data, eval_argument(call, "value")));
        return jui_expr_ok;
    }
    return joined(call, function == eval_and, result);
}

static bool local_byte(uint8_t byte) {
    return alphanumeric(byte) || byte == '.' || byte == '_' || byte == '%' || byte == '+' || byte == '-';
}

static bool domain_byte(uint8_t byte) {
    return alphanumeric(byte) || byte == '.' || byte == '-';
}

static uint32_t span_of(JuiBytes text, uint32_t from, bool local) {
    uint32_t spot = from;
    while (spot < text.length && (local ? local_byte(text.bytes[spot]) : domain_byte(text.bytes[spot]))) {
        spot++;
    }
    return spot;
}

static bool top_level(JuiBytes text, uint32_t from) {
    uint32_t dot = text.length;
    for (uint32_t i = from; i < text.length; i++) {
        dot = text.bytes[i] == '.' ? i : dot;
    }
    bool letters = dot > from && text.length - dot > least_domain;
    for (uint32_t i = dot + 1; letters && i < text.length; i++) {
        letters = letter(text.bytes[i]);
    }
    return letters;
}

bool eval_email_valid(JuiBytes text) {
    JuiBytes body = text;
    body.length -= body.length > 0 && body.bytes[body.length - 1] == '\n' ? 1 : 0;
    uint32_t local = span_of(body, 0, true);
    if (local == 0 || local >= body.length || body.bytes[local] != '@') {
        return false;
    }
    return span_of(body, local + 1, false) == body.length && top_level(body, local + 1);
}
