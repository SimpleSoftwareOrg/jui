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

JuiView jui_view_of(JuiRect rect, JuiShift shift);
JuiView jui_view_cut(JuiView view, JuiView bounds);
JuiRect jui_frame_visible_box(const JuiFrame *frame, uint32_t node);
JuiView jui_frame_view(const JuiFrame *frame, uint32_t node, uint32_t clip);

#endif
