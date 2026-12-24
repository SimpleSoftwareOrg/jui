#ifndef JUI_CORE_FRAME_ROWS_H
#define JUI_CORE_FRAME_ROWS_H

#include <stdint.h>

enum {
    jui_a11y_row_cap = 128,
    jui_a11y_row_positions = 5
};

typedef struct {
    uint32_t node;
    uint32_t row;
    uint32_t column;
    uint32_t role;
    uint32_t flags;
    uint32_t point;
    uint32_t size;
    uint32_t text_offset;
    uint32_t text_length;
    uint32_t position[jui_a11y_row_positions];
} JuiA11yRow;

typedef struct {
    JuiA11yRow rows[jui_a11y_row_cap];
    uint32_t count;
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

#endif
