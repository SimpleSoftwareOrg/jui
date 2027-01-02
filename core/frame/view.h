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

void jui_view_of(const JuiRect *rect, JuiShift shift, uint32_t unit, JuiView *view);
void jui_view_cut(const JuiView *view, const JuiView *bounds, JuiView *out);
__attribute__((warn_unused_result)) JuiRect jui_frame_visible_box(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) JuiView jui_frame_view(const JuiFrame *frame, uint32_t node, uint32_t clip, uint32_t unit);

#endif
