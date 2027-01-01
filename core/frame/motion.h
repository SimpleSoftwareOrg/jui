#ifndef JUI_CORE_FRAME_MOTION_H
#define JUI_CORE_FRAME_MOTION_H

#include "core/frame/frame.h"
#include "core/host/ways.h"

enum {
    jui_motion_full = 256,
    jui_motion_style_shift = 9,
    jui_motion_mask = 511,
    jui_motion_kept_cap = 7
};

typedef struct {
    uint32_t index;
    JuiDraw draw;
} JuiMotionKept;

__attribute__((warn_unused_result)) uint32_t jui_frame_open_line(const JuiEngine *engine, uint32_t caller);
__attribute__((warn_unused_result)) uint32_t jui_motion_share(uint32_t since, uint32_t now, uint32_t kind);
__attribute__((warn_unused_result)) uint32_t jui_motion_start(uint32_t now, uint32_t share, uint32_t kind);
void jui_motion_way(JuiEngine *engine, uint32_t node, uint32_t share);
void jui_motion_reset(JuiFrame *frame);
__attribute__((warn_unused_result)) uint32_t jui_motion_keep(JuiEngine *engine, JuiMotionKept kept[jui_motion_kept_cap]);
void jui_motion_restore(JuiEngine *engine, const JuiMotionKept *kept, uint32_t count);
void jui_effect_start(JuiEngine *engine, JuiPlace place, uint32_t point, bool held);
void jui_effect_end(JuiEngine *engine, bool counted);

#endif
