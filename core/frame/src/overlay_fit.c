#include "context.h"
#include "core/frame/panels.h"
#include "core/frame/scroll.h"

enum {
    fit_margin = 8,
    fit_halves = 2
};

typedef struct {
    int64_t start;
    int64_t length;
} Span;

static bool fits(int64_t start, int64_t length, int64_t room, int64_t margin) {
    return start >= margin && start + length + margin <= room;
}

static int64_t flipped(Span box, Span anchor) {
    bool pivot = box.start > anchor.start && box.start < anchor.start + anchor.length;
    int64_t mirror = anchor.start * fit_halves + anchor.length - box.start;
    return (pivot ? box.start : mirror) - box.length;
}

static int64_t kept_in(Span box, int64_t room) {
    int64_t last = room - fit_margin - box.length;
    if (last < fit_margin) {
        return room > box.length ? (room - box.length) / fit_halves : 0;
    }
    int64_t start = box.start < last ? box.start : last;
    return start < fit_margin ? fit_margin : start;
}

static int64_t fitted(Span box, Span anchor, int64_t room) {
    if (fits(box.start, box.length, room, 0)) {
        return box.start;
    }
    int64_t flip = flipped(box, anchor);
    return fits(flip, box.length, room, fit_margin) ? flip : kept_in(box, room);
}

static SdkPoint moved(SdkPoint point, int64_t across, int64_t down) {
    int64_t left = (int64_t)sdk_left(point) + across;
    int64_t top = (int64_t)sdk_top(point) + down;
    return sdk_point(jui_unsigned_part(left), jui_unsigned_part(top));
}

bool jui_frame_overlay_rect(const JuiFrame *frame, uint32_t overlay, JuiRect *rect) {
    const JuiOverlay *lifted = &frame->overlays[overlay];
    bool whole = lifted->layer == sdk_overlay_anchored && lifted->placed != 0 && lifted->children == 0;
    if (lifted->boxed == 0 && !whole) {
        return false;
    }
    JuiRect own = {frame->point[lifted->node], frame->size[lifted->node]};
    *rect = lifted->boxed != 0 ? lifted->box : own;
    return true;
}

static void move_roots(JuiFrame *frame, JuiOverlay *lifted, int64_t across, int64_t down) {
    lifted->box.point = moved(lifted->box.point, across, down);
    if (lifted->children == 0) {
        frame->point[lifted->node] = moved(frame->point[lifted->node], across, down);
        return;
    }
    for (uint32_t i = lifted->from; i < frame->count[lifted->node]; i++) {
        uint32_t child = frame->first[lifted->node] + i;
        frame->point[child] = moved(frame->point[child], across, down);
    }
}

void jui_frame_overlay_fit(JuiEngine *engine, uint32_t overlay) {
    JuiFrame *frame = &engine->frame;
    JuiOverlay *lifted = &frame->overlays[overlay];
    JuiRect box;
    if (lifted->layer != sdk_overlay_anchored || !jui_frame_overlay_rect(frame, overlay, &box) || lifted->caller >= frame->nodes) {
        return;
    }
    JuiShift from = jui_frame_origin(frame, lifted->caller);
    JuiShift shift = jui_frame_content_shift(frame, lifted->caller);
    SdkSize size = frame->size[lifted->caller];
    Span wide = {(int64_t)sdk_left(box.point) - shift.across, sdk_width(box.size)};
    Span tall = {(int64_t)sdk_top(box.point) - shift.down, sdk_height(box.size)};
    int64_t left = fitted(wide, (Span){from.across, sdk_width(size)}, sdk_width(engine->viewport));
    int64_t top = fitted(tall, (Span){from.down, sdk_height(size)}, sdk_height(engine->viewport));
    move_roots(frame, lifted, left - sdk_left(box.point), top - sdk_top(box.point));
}

static bool across(uint32_t start, uint32_t length, uint32_t from, uint32_t span) {
    return start < from + span && from < start + length;
}

uint32_t sdk_covered(SdkPoint point, SdkSize size) {
    const JuiFrame *frame = &context_engine()->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        JuiRect rect;
        bool above = frame->overlays[i].layer == sdk_overlay_anchored && jui_frame_overlay_rect(frame, i, &rect);
        if (above && across(sdk_left(point), sdk_width(size), sdk_left(rect.point), sdk_width(rect.size)) &&
            across(sdk_top(point), sdk_height(size), sdk_top(rect.point), sdk_height(rect.size))) {
            return 1;
        }
    }
    return 0;
}
