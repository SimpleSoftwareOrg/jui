#ifndef JUI_CORE_FRAME_PRESS_H
#define JUI_CORE_FRAME_PRESS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/rect.h"
#include "core/frame/states.h"

typedef struct {
    uint64_t down;
    JuiPlace place;
    SdkPoint point;
    JuiShift origin;
    uint32_t part;
    bool armed;
    bool finger;
    bool active;
    bool captured;
    bool unseen;
    bool held;
    bool drawn;
    bool turned;
} JuiPress;

#endif
