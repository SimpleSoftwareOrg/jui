#ifndef JUI_CORE_FRAME_MOTION_H
#define JUI_CORE_FRAME_MOTION_H

#include "core/frame/frame.h"

enum {
    jui_motion_whole = 1000,
    jui_feedback_effect_mask = 15,
    jui_feedback_ink_shift = 4,
    jui_feedback_alpha_shift = 12,
    jui_feedback_corner_shift = 20,
    jui_feedback_corner_mask = 15,
    jui_feedback_shape_shift = 24,
    jui_feedback_byte = 255,
    jui_effect_none = 0,
    jui_effect_wave = 1,
    jui_effect_ripple = 2,
    jui_scroll_bar_inset = 2,
    jui_scroll_bar_least = 24,
    jui_scroll_bar_opaque = 255,
    jui_scroll_bar_hold_us = 250000,
    jui_scroll_bar_appear_us = 100000,
    jui_scroll_bar_still_us = 500000,
    jui_scroll_bar_fade_us = 300000
};

typedef struct {
    uint32_t track_start;
    uint32_t track;
    uint32_t start;
    uint32_t length;
    uint32_t edge;
} JuiThumb;


uint32_t jui_ease(uint32_t progress);
uint32_t jui_motion_progress(uint64_t since, uint64_t now, uint64_t duration);
bool jui_feedback_alive(const JuiEngine *engine);
bool jui_scroll_thumb(const JuiScroll *scroll, JuiThumb *thumb);
uint32_t jui_scroll_bar_shown(const JuiEngine *engine, const JuiScroll *scroll);
bool jui_scroll_bar_fading(const JuiEngine *engine);

#endif
