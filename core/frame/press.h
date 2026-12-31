#ifndef JUI_CORE_FRAME_PRESS_H
#define JUI_CORE_FRAME_PRESS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/rect.h"
#include "core/frame/states.h"

typedef enum {
    jui_effect_live = 1,
    jui_effect_held = 2,
    jui_effect_counted = 4
} JuiEffectFlags;

typedef struct {
    JuiPlace place;
    SdkPoint point;
    uint32_t down;
    uint32_t lifted;
    uint8_t flags;
} JuiPressEffect;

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

typedef struct {
    uint32_t name;
    uint32_t type;
} JuiNamed;

typedef struct {
    uint64_t time;
    uint32_t sequence;
    uint32_t input;
    uint32_t item;
    JuiNamed control;
    uint32_t twin;
    uint16_t act;
} JuiSent;

typedef struct {
    uint32_t sequence;
    uint32_t node;
    uint32_t slot;
} JuiSentNow;

#endif
