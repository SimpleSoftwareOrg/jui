#ifndef JUI_PACKAGES_TABLE_TABLE_H
#define JUI_PACKAGES_TABLE_TABLE_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"

enum {
    table_sort_cap = 256,
    table_fixed_bytes = 32
};

const SdkPackage *table_package(void);
uint32_t table_format_fixed(int64_t value, uint32_t precision, uint8_t *out, uint32_t capacity);
uint32_t table_csv_field(const uint8_t *text, uint32_t length, uint8_t *out, uint32_t capacity);
void table_sort(const int64_t *keys, uint16_t *order, uint32_t count, bool descending);
bool table_number_passes(int64_t value, uint32_t operation, int64_t bound);

#endif
