#include "parts.h"

enum {
    code_bytes = 3,
    decimal_base = 10,
    amount_limit = 214748364
};

static FormMoneyStyle money_style(SdkNode node) {
    uint8_t code[code_bytes] = {'E', 'U', 'R'};
    (void)form_read_text(node, form_money_input_currency, code, code_bytes);
    FormMoneyStyle style = {',', ' ', 0};
    style.digits = form_currency_digits(code);
    return style;
}

SdkSize form_money_measure(SdkNode node, SdkSize max) {
    return form_field_measure(node, form_money_input_label, max);
}

void form_money_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint8_t text[form_money_bytes];
    SdkPoint inside = form_field_box(node, form_money_input_label, point, size);
    int32_t value = sdk_number(node, form_money_input_value);
    if (value == 0 && sdk_focused(node) == 0 && sdk_text_length(node, form_money_input_placeholder) > 0) {
        sdk_text_draw(node, form_money_input_placeholder, inside, sdk_style_placeholder);
    } else {
        form_draw_bytes(node, text, form_money_format(value, money_style(node), text, form_money_bytes), inside);
    }
    if (sdk_focused(node) != 0) {
        sdk_key_editor(node, sdk_editor_number);
    }
    sdk_a11y(node, sdk_role_textbox, form_money_input_label);
}

static int32_t bounded(SdkNode node, int32_t value) {
    int32_t low = sdk_number(node, form_money_input_min);
    int32_t high = sdk_number(node, form_money_input_max);
    int32_t raised = value < low ? low : value;
    return high > low && raised > high ? high : raised;
}

static bool typed(SdkNode node, uint32_t code_point) {
    int32_t value = sdk_number(node, form_money_input_value);
    if (code_point < '0' || code_point > '9' || value > amount_limit) {
        return false;
    }
    sdk_write_number(node, form_money_input_value, bounded(node, value * decimal_base + (int32_t)(code_point - '0')));
    return true;
}

uint32_t form_money_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_text) {
        return typed(node, argument) ? 1 : 0;
    }
    if (kind == sdk_event_key && (argument == sdk_key_backspace || argument == sdk_key_delete)) {
        int32_t value = sdk_number(node, form_money_input_value);
        sdk_write_number(node, form_money_input_value, argument == sdk_key_delete ? 0 : value / decimal_base);
        return 1;
    }
    return kind == sdk_event_press ? 1 : 0;
}
