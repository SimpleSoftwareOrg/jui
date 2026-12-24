#ifndef JUI_CORE_FRAME_MOTION_H
#define JUI_CORE_FRAME_MOTION_H

#include "core/frame/frame.h"

enum {
    jui_motion_full = 256,
    jui_motion_style_shift = 9,
    jui_motion_mask = 511,
    jui_motion_kept_cap = 8
};

typedef struct {
    uint32_t index;
    JuiDraw draw;
} JuiMotionKept;

void jui_motion_reset(JuiFrame *frame);
uint32_t jui_motion_keep(const JuiEngine *engine, JuiMotionKept kept[jui_motion_kept_cap]);
void jui_motion_forget(JuiFrame *frame);
void jui_motion_restore(JuiEngine *engine, const JuiMotionKept *kept, uint32_t count);

#endif
