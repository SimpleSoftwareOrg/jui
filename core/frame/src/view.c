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

void jui_view_of_raw(SdkPoint point, SdkSize size, JuiShift shift, JuiView *view) {
    span_of(sdk_left(point), sdk_width(size), shift.across, &view->across);
    span_of(sdk_top(point), sdk_height(size), shift.down, &view->down);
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

__attribute__((minsize)) uint32_t jui_frame_view_split(const JuiFrame *frame, const JuiDraw *draw, uint32_t split, JuiView *views) {
    JuiView full = {{-INT32_MAX, INT32_MAX}, {-INT32_MAX, INT32_MAX}};
    views[0] = full;
    views[1] = full;
    uint32_t node = draw->node;
    uint32_t clip = draw->clip;
    uint32_t slot = split == jui_row_none ? 1 : 0;
    uint32_t mask = 0;
    JuiView *target = &views[slot];
    for (uint32_t level = 0; level < jui_frame_level_cap && node < frame->nodes && clips(frame, clip); level++) {
        if (node == split) {
            slot = 1;
            target = &views[1];
        }
        if (frame->inner[node] == clip && frame->clip[node] != clip) {
            JuiView own;
            jui_view_of(frame->clips[clip - 1], jui_frame_outer_shift(frame, node), &own);
            jui_view_cut(target, &own, target);
            mask |= 1u << slot;
            clip = frame->clip[node];
        }
        node = around(frame, node);
    }
    return mask;
}

void jui_frame_view(const JuiFrame *frame, uint32_t node, uint32_t clip, JuiView *view) {
    JuiView views[2];
    (void)jui_frame_view_split(frame, &(JuiDraw){.node = node, .clip = clip}, jui_row_none, views);
    *view = views[1];
}
