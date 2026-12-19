#ifndef JUI_CORE_FRAME_READS_H
#define JUI_CORE_FRAME_READS_H

#include <stdint.h>

enum {
    jui_scratch_bytes = 256,
    jui_row_field_cap = 4
};

typedef struct {
    uint32_t node;
    uint32_t slot;
    uint32_t row;
    uint32_t key_node;
    uint32_t key_slot;
} JuiRowField;

typedef struct {
    uint8_t scratch[jui_scratch_bytes];
    uint32_t scratch_used;
    JuiRowField row_fields[jui_row_field_cap];
    uint32_t row_field_next;
    uint32_t row_key_node;
    uint32_t row_key_slot;
} JuiReads;

#endif
