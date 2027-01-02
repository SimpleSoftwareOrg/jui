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

__attribute__((warn_unused_result)) uint32_t form_currency_digits(const uint8_t *code);
__attribute__((warn_unused_result)) uint32_t form_money_format(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) FormMoneyStyle form_money_locale(const uint8_t *tag, uint32_t length);
__attribute__((warn_unused_result)) uint32_t form_money_text(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t form_money_decimal(const uint8_t *text, uint32_t length, FormMoneyStyle style);
__attribute__((warn_unused_result)) bool form_money_parse(const uint8_t *text, uint32_t length, FormMoneyStyle style, int64_t *minor);
__attribute__((warn_unused_result)) bool form_money_other_currency(const uint8_t *text, uint32_t length, const uint8_t *code);

#endif
