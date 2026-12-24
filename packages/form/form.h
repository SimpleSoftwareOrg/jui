#ifndef JUI_PACKAGES_FORM_FORM_H
#define JUI_PACKAGES_FORM_FORM_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"
#include "packages/form/money.h"

enum { form_date_bytes = 10 };

typedef struct {
    uint32_t year;
    uint32_t month;
    uint32_t day;
} FormDate;

extern const SdkPackage form_descriptor;
const SdkPackage *form_package(void);
uint32_t form_date_format(FormDate date, uint8_t *out);
bool form_date_parse(const uint8_t *text, uint32_t length, FormDate *date);
uint32_t form_days_in_month(uint32_t year, uint32_t month);
uint32_t form_weekday(FormDate date);
uint32_t form_serial(FormDate date);
FormDate form_date_of(uint32_t serial);
FormDate form_today(void);
uint32_t form_months_moved(uint32_t serial, int32_t count);

#endif
