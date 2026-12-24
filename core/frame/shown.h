#ifndef JUI_CORE_FRAME_SHOWN_H
#define JUI_CORE_FRAME_SHOWN_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/rect.h"

enum {
    jui_shown_cap = 200,
    jui_shown_pictures = 6,
    jui_shown_us = 200000,
    jui_shown_ground = UINT16_MAX
};

typedef struct {
    uint16_t row;
    uint16_t act;
    uint32_t item;
    uint32_t part;
    JuiRect rect;
    JuiShift origin;
} JuiShownTarget;

typedef struct {
    uint64_t end;
    uint32_t count;
    bool cropped;
    bool replaced;
} JuiShownPicture;

typedef struct {
    JuiShownTarget targets[jui_shown_cap];
    JuiShownPicture pictures[jui_shown_pictures];
    uint32_t count;
    uint32_t used;
    bool acted;
} JuiShown;

#endif
