#include "core/frame/view.h"

#include "core/frame/scroll.h"

static void span_of(uint32_t start, uint32_t length, int32_t moved, JuiSpan *span) {
    int64_t first = (int64_t)start - moved;
    *span = (JuiSpan){jui_signed_part(first), jui_signed_part(first + length)};
}

static int32_t within(int32_t place, const JuiSpan *bounds) {
    int32_t least = place > bounds->start ? place : bounds->start;
    return least < bounds->end ? least : bounds->end;
}

static void span_cut(const JuiSpan *span, const JuiSpan *bounds, JuiSpan *out) {
    int32_t start = within(span->start, bounds);
    int32_t end = within(span->end, bounds);
    *out = (JuiSpan){start, end};
}

void jui_view_of(const JuiRect *rect, JuiShift shift, uint32_t unit, JuiView *view) {
    span_of(sdk_left(rect->point) * unit, sdk_width(rect->size) * unit, shift.across, &view->across);
    span_of(sdk_top(rect->point) * unit, sdk_height(rect->size) * unit, shift.down, &view->down);
}

__attribute__((noinline)) void jui_view_cut(const JuiView *view, const JuiView *bounds, JuiView *out) {
    span_cut(&view->across, &bounds->across, &out->across);
    span_cut(&view->down, &bounds->down, &out->down);
}

JuiRect jui_frame_visible_box(const JuiFrame *frame, uint32_t node) {
    const JuiScroll *scroll = jui_frame_scroll_of(frame, node);
    bool whole = scroll != 0 && scroll->rect.point == frame->point[node];
    return whole ? scroll->rect : (JuiRect){frame->point[node], frame->size[node]};
}

static bool clips(const JuiFrame *frame, uint32_t clip) {
    return clip != 0 && clip <= frame->clip_count && clip <= jui_clip_cap;
}

static uint32_t around(const JuiFrame *frame, uint32_t node) {
    return jui_frame_overlay_of(frame, node) == jui_overlay_cap ? frame->parent[node] : jui_frame_node_cap;
}

JuiView jui_frame_view(const JuiFrame *frame, uint32_t node, uint32_t clip, uint32_t unit) {
    JuiView view = (JuiView){{-INT32_MAX, INT32_MAX}, {-INT32_MAX, INT32_MAX}};
    for (uint32_t level = 0; level < jui_frame_level_cap && node < frame->nodes && clips(frame, clip); level++) {
        if (frame->inner[node] == clip && frame->clip[node] != clip) {
            JuiView own;
            jui_view_of(&frame->clips[clip - 1], jui_frame_shift(frame, node, false, (int32_t)unit), unit, &own);
            jui_view_cut(&view, &own, &view);
            clip = frame->clip[node];
        }
        node = around(frame, node);
    }
    return view;
}
