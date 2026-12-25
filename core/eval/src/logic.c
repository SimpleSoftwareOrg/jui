#include "internal.h"

enum {
    control_last = 0x20,
    least_values = 2,
    least_domain = 2
};

static JuiExprStatus joined(const EvalCall *call, bool every, JuiValue *result) {
    JuiValue values;
    eval_argument(call, "values", &values);
    uint32_t count = eval_listed_raw(call, &values) ? jui_expr_length_raw(call->data, &values) : 0;
    JuiBytes none = {0, 0};
    if (count < least_values) {
        return eval_fail(every ? "AndFunction requires at least 2 values" : "OrFunction requires at least 2 values", none);
    }
    bool found = every;
    for (uint32_t i = 0; i < count && found == every; i++) {
        JuiValue item;
        JuiExprStore store = {call->expr, call->data};
        jui_expr_item_raw(&store, &values, i, &item);
        found = jui_eval_boolean_raw(call->expr, call->data, &item);
    }
    eval_flag(found, result);
    return jui_expr_ok;
}

JuiExprStatus eval_logic(const EvalCall *call, EvalFunction function, JuiValue *result) {
    if (function == eval_not) {
        JuiValue value;
        eval_argument(call, "value", &value);
        eval_flag(!jui_eval_boolean_raw(call->expr, call->data, &value), result);
        return jui_expr_ok;
    }
    return joined(call, function == eval_and, result);
}

static bool local_byte(uint8_t byte) {
    return eval_alphanumeric(byte) || byte == '.' || byte == '_' || byte == '%' || byte == '+' || byte == '-';
}

static bool domain_byte(uint8_t byte) {
    return eval_alphanumeric(byte) || byte == '.' || byte == '-';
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
        letters = eval_letter(text.bytes[i]);
    }
    return letters;
}

bool eval_email_valid_raw(const uint8_t *bytes, uint32_t length) {
    JuiBytes body = {bytes, length};
    body.length -= body.length > 0 && body.bytes[body.length - 1] == '\n' ? 1 : 0;
    uint32_t local = span_of(body, 0, true);
    if (local == 0 || local >= body.length || body.bytes[local] != '@') {
        return false;
    }
    return span_of(body, local + 1, false) == body.length && top_level(body, local + 1);
}
