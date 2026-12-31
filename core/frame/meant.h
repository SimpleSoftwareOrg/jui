#ifndef JUI_CORE_FRAME_MEANT_H
#define JUI_CORE_FRAME_MEANT_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/states.h"

enum {
    jui_meant_again_us = 500000,
    jui_meant_told_us = 5000000,
    jui_sent_again_us = 2000000
};

static const uint32_t jui_act_never = UINT32_MAX;

typedef struct {
    JuiPlace place;
    JuiPlace told;
    uint64_t time;
    uint64_t told_at;
    uint32_t act;
    uint32_t parts;
    bool changed;
    bool unsent;
    bool unseen;
} JuiMeant;

#endif
