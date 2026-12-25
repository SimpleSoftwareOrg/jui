#ifndef JUI_CORE_FRAME_ROWS_H
#define JUI_CORE_FRAME_ROWS_H

#include <stdint.h>

#include "core/sdk/sdk_types.h"

enum {
    jui_a11y_row_cap = sdk_a11y_row_cap,
    jui_a11y_row_unseen_cap = 64,
    jui_a11y_row_positions = 5
};

typedef struct {
    uint32_t row;
    uint32_t flags;
    uint32_t point;
    uint32_t size;
    uint32_t text_offset;
    uint32_t down[2];
    uint16_t across[2];
    uint16_t text_length;
    uint16_t node;
    uint16_t column;
    uint8_t role;
    uint8_t level;
} JuiA11yRow;

typedef struct {
    JuiA11yRow rows[jui_a11y_row_cap];
    uint32_t count;
    uint32_t unseen;
} JuiA11yRows;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t first;
    uint32_t count;
    uint32_t seen_first;
    uint32_t seen_count;
    uint64_t seen_since;
} JuiWindowReport;

typedef struct {
    uint32_t top;
    uint32_t first;
    uint32_t last;
    uint32_t bottom;
    uint32_t total;
} JuiToldRows;

#endif
