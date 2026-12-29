#ifndef JUI_PACKAGES_FORM_MONEY_H
#define JUI_PACKAGES_FORM_MONEY_H

#include <stdbool.h>
#include <stdint.h>

enum { form_money_bytes = 32 };

typedef struct {
    uint8_t decimal;
    uint8_t group;
    uint32_t digits;
    bool before;
    uint8_t code[3];
} FormMoneyStyle;

uint32_t form_currency_digits(const uint8_t *code);
uint32_t form_money_format(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity);
FormMoneyStyle form_money_locale(const uint8_t *tag, uint32_t length);
uint32_t form_money_text(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity);
uint32_t form_money_decimal(const uint8_t *text, uint32_t length, FormMoneyStyle style);
bool form_money_parse(const uint8_t *text, uint32_t length, FormMoneyStyle style, int64_t *minor);
bool form_money_other_currency(const uint8_t *text, uint32_t length, const uint8_t *code);

#endif
