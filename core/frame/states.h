#ifndef JUI_CORE_FRAME_STATES_H
#define JUI_CORE_FRAME_STATES_H

#include <stdint.h>

enum {
    jui_item_state_cap = 256
};

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t value;
} JuiItemState;

typedef struct {
    JuiItemState items[jui_item_state_cap];
    uint32_t count;
    uint32_t dropped;
} JuiItemStates;

#endif
