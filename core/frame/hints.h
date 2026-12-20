#ifndef JUI_FRAME_HINTS_H
#define JUI_FRAME_HINTS_H

#include <stdint.h>

enum {
    jui_size_hint_cap = 64
};

typedef struct {
    uint16_t width;
    uint16_t height;
    uint32_t catalog;
    uint32_t kind;
} JuiSizeHint;

typedef struct {
    JuiSizeHint hints[jui_size_hint_cap];
    uint32_t count;
    uint32_t dropped;
} JuiSizeHints;

#endif
