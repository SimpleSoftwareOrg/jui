#ifndef JUI_CORE_FRAME_WAYS_H
#define JUI_CORE_FRAME_WAYS_H

#include <stdbool.h>
#include <stdint.h>

enum {
    jui_way_effect_none = 0,
    jui_way_effect_wave = 1,
    jui_way_effect_ripple = 2
};

enum {
    jui_wave_alpha = 51,
    jui_ripple_alpha = 26
};

typedef struct {
    uint32_t draw;
    uint32_t point;
    uint32_t progress;
    uint32_t alpha;
    uint32_t kind;
} JuiWayEffect;

typedef struct {
    uint32_t drawn;
    bool moving;
    bool shown;
    bool after_shown;
    JuiWayEffect effect;
} JuiWays;

#endif
