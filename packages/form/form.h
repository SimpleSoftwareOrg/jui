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
__attribute__((warn_unused_result)) const SdkPackage *form_package(void);
void form_date_format(FormDate date, uint8_t *out);
__attribute__((warn_unused_result)) bool form_date_parse(const uint8_t *text, uint32_t length, FormDate *date);
__attribute__((warn_unused_result)) uint32_t form_days_in_month(uint32_t year, uint32_t month);
__attribute__((warn_unused_result)) uint32_t form_weekday(FormDate date);
__attribute__((warn_unused_result)) uint32_t form_serial(FormDate date);
__attribute__((warn_unused_result)) FormDate form_date_of(uint32_t serial);
__attribute__((warn_unused_result)) FormDate form_today(void);
__attribute__((warn_unused_result)) uint32_t form_months_moved(uint32_t serial, int32_t count);

#endif
