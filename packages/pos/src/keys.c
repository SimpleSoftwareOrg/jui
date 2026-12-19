#include "parts.h"

enum {
    decimal_base = 10,
    hundred = 100
};

static const uint8_t key_digits[pos_keypad_keys_total] = {7, 8, 9, 4, 5, 6, 1, 2, 3, 0, 0, 0};

uint32_t pos_keypad_digit(uint32_t value, uint32_t digit, uint32_t max) {
    if (digit > max || value > (max - digit) / decimal_base) {
        return value;
    }
    return value * decimal_base + digit;
}

uint32_t pos_keypad_apply(uint32_t value, uint32_t key, uint32_t max) {
    if (key == pos_key_delete) {
        return value / decimal_base;
    }
    if (key == pos_key_double_zero) {
        return value > max / hundred ? value : value * hundred;
    }
    return key < pos_keypad_keys_total ? pos_keypad_digit(value, key_digits[key], max) : value;
}

uint32_t pos_grid_rows(uint32_t count, uint32_t columns) {
    uint32_t across = pos_more(columns, 1);
    return (count + across - 1) / across;
}

uint32_t pos_grid_cell(uint32_t width, uint32_t columns, uint32_t gap) {
    uint32_t across = pos_more(columns, 1);
    uint32_t gaps = gap * (across - 1);
    return width > gaps ? (width - gaps) / across : 0;
}
