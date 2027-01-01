#ifndef JUI_CORE_FRAME_SRC_ITEMS_H
#define JUI_CORE_FRAME_SRC_ITEMS_H

#include "context.h"

enum {
    items_decimal_base = 10,
    items_digit_cap = 10,
    items_path_bytes = 160,
    items_text_cap = 128
};

typedef struct {
    uint8_t bytes[items_path_bytes];
    uint32_t base;
} ItemPath;

typedef struct {
    uint8_t bytes[items_text_cap];
    uint32_t length;
} ItemText;

__attribute__((warn_unused_result)) uint32_t items_digits(uint8_t *out, uint64_t number);
void items_value(SdkNode node, uint32_t slot, uint32_t index, JuiValue *item);
__attribute__((warn_unused_result)) bool items_open(ItemPath *path, JuiBytes base);
__attribute__((warn_unused_result)) JuiBytes items_array(const ItemPath *path);
__attribute__((warn_unused_result)) JuiBytes items_path(ItemPath *path, uint32_t index);
__attribute__((warn_unused_result)) uint32_t items_count(const JuiValue *list);
__attribute__((warn_unused_result)) bool items_text(const JuiValue *list, uint32_t index, JuiBytes *text);
__attribute__((warn_unused_result)) uint32_t items_find(const JuiValue *list, JuiBytes wanted);
__attribute__((warn_unused_result)) bool items_keep(SdkNode node, uint32_t option, ItemText *chosen);
__attribute__((warn_unused_result)) uint32_t items_place(SdkNode node, uint32_t slot, const ItemText *chosen);
void items_clear(LocalBatch *batch, const ItemPath *path);

#endif
