#ifndef JUI_CORE_FRAME_RECT_H
#define JUI_CORE_FRAME_RECT_H

#include <stdint.h>

#include "core/sdk/sdk.h"

typedef struct {
    SdkPoint point;
    SdkSize size;
} JuiRect;

typedef struct {
    int32_t across;
    int32_t down;
} JuiShift;

#endif
