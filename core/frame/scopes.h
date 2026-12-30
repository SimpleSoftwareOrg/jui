#ifndef JUI_CORE_FRAME_SCOPES_H
#define JUI_CORE_FRAME_SCOPES_H

#include <stdint.h>

typedef struct {
    uint32_t component;
    uint32_t item;
    uint32_t layer;
    uint32_t sequence;
    uint32_t since;
    uint32_t rested;
} JuiOpenOverlay;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t opener_row;
    uint32_t opener_item;
    uint32_t trap;
    uint32_t list;
    uint32_t index;
    uint32_t caret;
    uint32_t anchor;
} JuiScope;

#endif
