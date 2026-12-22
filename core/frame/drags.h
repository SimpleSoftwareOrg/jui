#ifndef JUI_CORE_FRAME_DRAGS_H
#define JUI_CORE_FRAME_DRAGS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/sdk/sdk.h"

enum { jui_drag_area_cap = 32 };

typedef struct {
    uint32_t node;
    uint32_t row;
    uint32_t item;
    SdkPoint point;
    SdkSize size;
} JuiDragArea;

typedef struct {
    JuiDragArea items[jui_drag_area_cap];
    uint32_t count;
} JuiDragAreas;

typedef struct {
    bool armed;
    bool active;
    SdkPoint start;
    int32_t used;
} JuiPan;

typedef struct {
    uint32_t row;
    uint32_t item;
    bool active;
} JuiCapture;

#endif
