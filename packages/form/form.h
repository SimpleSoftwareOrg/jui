#ifndef JUI_PACKAGES_FORM_FORM_H
#define JUI_PACKAGES_FORM_FORM_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"

enum {
    form_money_bytes = 32,
    form_date_bytes = 10
};

typedef struct {
    uint32_t year;
    uint32_t month;
    uint32_t day;
} FormDate;

typedef struct {
    uint8_t decimal;
    uint8_t group;
    uint32_t digits;
    bool before;
    uint8_t code[3];
} FormMoneyStyle;

extern const SdkPackage form_descriptor;
const SdkPackage *form_package(void);
uint32_t form_currency_digits(const uint8_t *code);
uint32_t form_money_format(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity);
FormMoneyStyle form_money_locale(const uint8_t *tag, uint32_t length);
uint32_t form_money_text(int64_t minor, FormMoneyStyle style, uint8_t *out, uint32_t capacity);
bool form_money_parse(const uint8_t *text, uint32_t length, FormMoneyStyle style, int64_t *minor);
uint32_t form_date_format(FormDate date, uint8_t *out);
bool form_date_parse(const uint8_t *text, uint32_t length, FormDate *date);
uint32_t form_days_in_month(uint32_t year, uint32_t month);
uint32_t form_weekday(FormDate date);
uint32_t form_serial(FormDate date);
FormDate form_date_of(uint32_t serial);
FormDate form_today(void);
uint32_t form_months_moved(uint32_t serial, int32_t count);
bool form_prefix_match(const uint8_t *text, uint32_t length, const uint8_t *query, uint32_t count);

#endif
