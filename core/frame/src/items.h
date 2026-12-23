#ifndef JUI_CORE_FRAME_SRC_ITEMS_H
#define JUI_CORE_FRAME_SRC_ITEMS_H

#include "context.h"

enum {
    items_decimal_base = 10,
    items_digit_cap = 10,
    items_path_bytes = 160
};

typedef struct {
    uint8_t bytes[items_path_bytes];
    uint32_t base;
} ItemPath;

uint32_t items_digits(uint8_t *out, uint32_t number);
bool items_open(ItemPath *path, JuiBytes base);
JuiBytes items_array(const ItemPath *path);
JuiBytes items_path(ItemPath *path, uint32_t index);
bool items_text(JuiValue list, uint32_t index, JuiBytes *text);
uint32_t items_find(JuiValue list, JuiBytes wanted);

#endif
