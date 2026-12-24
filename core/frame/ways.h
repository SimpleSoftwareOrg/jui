#ifndef JUI_CORE_FRAME_WAYS_H
#define JUI_CORE_FRAME_WAYS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t drawn;
    bool moving;
    bool shown;
    bool after_shown;
} JuiWays;

#endif
