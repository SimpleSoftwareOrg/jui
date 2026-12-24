#include "packages/form/money.h"
#include "parts.h"

enum {
    code_bytes = 3,
    locale_bytes = 16,
    shown_bytes = 40,
    dash_lead = 0xE2
};

static uint32_t copied(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity) {
    SdkTextSpan span = {out, capacity, 0};
    return pos_less(sdk_text_copy(node, slot, &span), capacity);
}

static void put_money(SdkNode node) {
    uint8_t tag[locale_bytes];
    uint8_t shown[shown_bytes];
    FormMoneyStyle style = form_money_locale(tag, copied(node, pos_keypad_locale, tag, locale_bytes));
    (void)copied(node, pos_keypad_currency, style.code, code_bytes);
    style.digits = form_currency_digits(style.code);
    uint32_t length = form_money_text(sdk_number_wide(node, pos_keypad_value), style, shown, shown_bytes);
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(shown[i]);
    }
}

uint32_t pos_readout(SdkNode node) {
    uint32_t figure = sdk_figure(node, pos_keypad_value, 0, 0);
    bool given = sdk_holds(node) == 0 || sdk_text_length(node, pos_keypad_value) > 0;
    bool money = sdk_text_length(node, pos_keypad_currency) > 0;
    if (given && (!money || sdk_text_byte(node, figure, 0) == dash_lead)) {
        return figure;
    }
    sdk_scratch_clear();
    if (money) {
        put_money(node);
    } else {
        pos_put_text("0");
    }
    return sdk_ref_scratch;
}
