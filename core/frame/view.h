#ifndef JUI_CORE_FRAME_VIEW_H
#define JUI_CORE_FRAME_VIEW_H

#include "core/frame/frame.h"

typedef struct {
    int32_t start;
    int32_t end;
} JuiSpan;

typedef struct {
    JuiSpan across;
    JuiSpan down;
} JuiView;

JuiView jui_view_of_raw(SdkPoint point, SdkSize size, int32_t across, int32_t down);
JuiView jui_view_cut(JuiView view, JuiView bounds);
JuiRect jui_frame_visible_box(const JuiFrame *frame, uint32_t node);
JuiView jui_frame_view(const JuiFrame *frame, uint32_t node, uint32_t clip);

static inline JuiView jui_view_of(JuiRect rect, JuiShift shift) {
    return jui_view_of_raw(rect.point, rect.size, shift.across, shift.down);
}

#endif
