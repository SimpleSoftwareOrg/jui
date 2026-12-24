#include "core/frame/view.h"

#include "core/frame/scroll.h"

static JuiSpan span_of(uint32_t start, uint32_t length, int32_t moved) {
    int64_t first = (int64_t)start - moved;
    return (JuiSpan){jui_signed_part(first), jui_signed_part(first + length)};
}

static int32_t within(int32_t place, JuiSpan bounds) {
    int32_t least = place > bounds.start ? place : bounds.start;
    return least < bounds.end ? least : bounds.end;
}

static JuiSpan span_cut(JuiSpan span, JuiSpan bounds) {
    return (JuiSpan){within(span.start, bounds), within(span.end, bounds)};
}

JuiView jui_view_of(JuiRect rect, JuiShift shift) {
    return (JuiView){span_of(sdk_left(rect.point), sdk_width(rect.size), shift.across),
                     span_of(sdk_top(rect.point), sdk_height(rect.size), shift.down)};
}

JuiView jui_view_cut(JuiView view, JuiView bounds) {
    return (JuiView){span_cut(view.across, bounds.across), span_cut(view.down, bounds.down)};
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

JuiView jui_frame_view(const JuiFrame *frame, uint32_t node, uint32_t clip) {
    JuiView view = {{-INT32_MAX, INT32_MAX}, {-INT32_MAX, INT32_MAX}};
    for (uint32_t level = 0; level < jui_frame_level_cap && node < frame->nodes && clips(frame, clip); level++) {
        if (frame->inner[node] == clip && frame->clip[node] != clip) {
            view = jui_view_cut(view, jui_view_of(frame->clips[clip - 1], jui_frame_content_shift(frame, node)));
            clip = frame->clip[node];
        }
        node = around(frame, node);
    }
    return view;
}
