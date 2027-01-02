#ifndef JUI_PACKAGES_POS_POS_H
#define JUI_PACKAGES_POS_POS_H

#include <stdint.h>

#include "core/sdk/sdk.h"

enum {
    pos_keypad_columns = 3,
    pos_keypad_rows = 4,
    pos_keypad_keys_total = 12,
    pos_key_double_zero = 9,
    pos_key_delete = 11,
    pos_key_ok = 12,
    pos_key_none = 13
};

extern const SdkPackage pos_descriptor;
__attribute__((warn_unused_result)) const SdkPackage *pos_package(void);
__attribute__((warn_unused_result)) uint32_t pos_keypad_apply(uint32_t value, uint32_t key, uint32_t max);
__attribute__((warn_unused_result)) uint32_t pos_keypad_digit(uint32_t value, uint32_t digit, uint32_t max);
__attribute__((warn_unused_result)) uint32_t pos_grid_rows(uint32_t count, uint32_t columns);
__attribute__((warn_unused_result)) uint32_t pos_grid_cell(uint32_t width, uint32_t columns, uint32_t gap);

#endif
