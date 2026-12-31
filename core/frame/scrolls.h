#ifndef JUI_CORE_FRAME_SCROLLS_H
#define JUI_CORE_FRAME_SCROLLS_H

#include "core/frame/rect.h"

typedef struct {
    uint32_t node;
    JuiRect rect;
    uint32_t content;
    uint32_t offset;
    uint32_t axis;
    uint32_t remainder;
    int32_t over;
    int32_t fine;
    uint32_t guessed;
    uint32_t row;
    uint32_t whole;
} JuiScroll;

#endif
