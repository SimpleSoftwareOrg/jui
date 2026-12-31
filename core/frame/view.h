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

void jui_view_of_raw(SdkPoint point, SdkSize size, JuiShift shift, JuiView *view);
void jui_view_cut(const JuiView *view, const JuiView *bounds, JuiView *out);
JuiRect jui_frame_visible_box(const JuiFrame *frame, uint32_t node);
uint32_t jui_frame_view_split(const JuiFrame *frame, const JuiDraw *draw, uint32_t split, JuiView *views);
void jui_frame_view(const JuiFrame *frame, uint32_t node, uint32_t clip, JuiView *view);

static inline void jui_view_of(JuiRect rect, JuiShift shift, JuiView *view) {
    jui_view_of_raw(rect.point, rect.size, shift, view);
}

#endif
