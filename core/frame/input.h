#ifndef JUI_CORE_FRAME_INPUT_H
#define JUI_CORE_FRAME_INPUT_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"

typedef struct {
    uint32_t phase;
    JuiBytes text;
    uint32_t start;
    uint32_t end;
} JuiTextInput;

typedef struct {
    uint32_t row;
    uint32_t item;
    bool unseen;
    bool held;
    bool drawn;
} JuiPressShown;

#endif
