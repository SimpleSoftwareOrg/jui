#include "parts.h"

enum {
    code_bytes = 3,
    locale_bytes = 16,
    shown_bytes = 40,
    decimal_base = 10,
    amount_limit = 214748364,
    negative_pending = 1
};

static FormMoneyStyle money_style(SdkNode node, uint8_t *code) {
    uint8_t tag[locale_bytes];
    uint32_t length = form_read_text(node, form_money_input_locale, tag, locale_bytes);
    FormMoneyStyle style = form_money_locale(tag, length);
    (void)form_read_text(node, form_money_input_currency, code, code_bytes);
    style.digits = form_currency_digits(code);
    return style;
}

static bool pending(SdkNode node) {
    return (sdk_state(node) & negative_pending) != 0;
}

static bool outside(SdkNode node, int32_t value) {
    int32_t low = sdk_number(node, form_money_input_min);
    int32_t high = sdk_number(node, form_money_input_max);
    return value < low || (high > low && value > high);
}

SdkSize form_money_measure(SdkNode node, SdkSize max) {
    return form_field_measure(node, form_money_input_label, max);
}

static uint32_t shown(SdkNode node, int32_t value, uint8_t *text) {
    uint8_t code[code_bytes] = {'E', 'U', 'R'};
    FormMoneyStyle style = money_style(node, code);
    uint32_t sign = pending(node) && value == 0 ? 1 : 0;
    text[0] = '-';
    return form_money_text(value, style, code, text + sign, shown_bytes - sign) + sign;
}

void form_money_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint8_t text[shown_bytes];
    int32_t value = sdk_number(node, form_money_input_value);
    uint32_t invalid = outside(node, value) ? sdk_variant_error : 0;
    SdkPoint inside = form_field_box_marked(node, form_money_input_label, point, size, invalid);
    uint32_t length = shown(node, value, text);
    if (value == 0 && sdk_focused(node) == 0 && sdk_text_length(node, form_money_input_placeholder) > 0) {
        sdk_text_draw(node, form_money_input_placeholder, inside, sdk_style_placeholder);
    } else {
        form_draw_bytes(node, text, length, inside);
    }
    if (sdk_focused(node) != 0) {
        sdk_key_editor(node, sdk_editor_number);
    }
    sdk_a11y(node, sdk_role_textbox, form_money_input_label);
    form_scratch_of(text, length);
    sdk_a11y_state(node, invalid != 0 ? sdk_a11y_invalid : 0, sdk_ref_scratch);
}

static bool fits(SdkNode node, int32_t next) {
    int32_t low = sdk_number(node, form_money_input_min);
    int32_t high = sdk_number(node, form_money_input_max);
    return !(high > low && next > high) && !(next < 0 && next < low);
}

static bool typed_digit(SdkNode node, uint32_t code_point) {
    int32_t value = sdk_number(node, form_money_input_value);
    bool negative = value < 0 || pending(node);
    int32_t digit = (int32_t)(code_point - '0');
    int32_t next = negative ? value * decimal_base - digit : value * decimal_base + digit;
    if (value >= amount_limit || value <= -amount_limit || !fits(node, next)) {
        return false;
    }
    sdk_set_state(node, next == 0 && negative ? negative_pending : 0);
    sdk_write_number(node, form_money_input_value, next);
    return true;
}

static bool typed_minus(SdkNode node) {
    int32_t value = sdk_number(node, form_money_input_value);
    if (sdk_number(node, form_money_input_min) >= 0 || !fits(node, -value)) {
        return false;
    }
    sdk_set_state(node, value == 0 && !pending(node) ? negative_pending : 0);
    sdk_write_number(node, form_money_input_value, -value);
    return true;
}

static bool typed(SdkNode node, uint32_t code_point) {
    if (code_point == '-') {
        return typed_minus(node);
    }
    return code_point >= '0' && code_point <= '9' && typed_digit(node, code_point);
}

static int32_t major_unit(SdkNode node) {
    uint8_t code[code_bytes] = {'E', 'U', 'R'};
    int32_t unit = 1;
    for (uint32_t i = money_style(node, code).digits; i > 0; i--) {
        unit *= decimal_base;
    }
    return unit;
}

static uint32_t stepped(SdkNode node, uint32_t key) {
    int32_t value = sdk_number(node, form_money_input_value);
    int32_t next = key == sdk_key_up ? value + major_unit(node) : value - major_unit(node);
    int32_t low = sdk_number(node, form_money_input_min);
    int32_t high = sdk_number(node, form_money_input_max);
    next = next < low ? low : next;
    next = high > low && next > high ? high : next;
    if (next > amount_limit * decimal_base || next < -amount_limit * decimal_base) {
        return 1;
    }
    sdk_set_state(node, 0);
    sdk_write_number(node, form_money_input_value, next);
    return 1;
}

static uint32_t erased(SdkNode node, uint32_t key) {
    int32_t value = sdk_number(node, form_money_input_value);
    sdk_set_state(node, 0);
    sdk_write_number(node, form_money_input_value, key == sdk_key_delete ? 0 : value / decimal_base);
    return 1;
}

uint32_t form_money_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_text) {
        return typed(node, argument) ? 1 : 0;
    }
    bool erase = argument == sdk_key_backspace || argument == sdk_key_delete;
    if (kind == sdk_event_key && erase) {
        return erased(node, argument);
    }
    if (kind == sdk_event_key && (argument == sdk_key_up || argument == sdk_key_down)) {
        return stepped(node, argument);
    }
    return kind == sdk_event_press ? 1 : 0;
}
