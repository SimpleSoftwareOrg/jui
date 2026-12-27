#include "context.h"
#include "core/frame/panels.h"
#include "core/frame/scroll.h"

enum {
    fit_margin = 8,
    fit_halves = 2,
    fit_rows = 3
};

typedef struct {
    int32_t start;
    int32_t length;
} Span;

static bool fits(int32_t start, int32_t length, int32_t room, int32_t margin) {
    return start >= margin && start + length + margin <= room;
}

static int32_t flipped(Span box, Span anchor) {
    bool pivot = box.start > anchor.start && box.start < anchor.start + anchor.length;
    int32_t mirror = anchor.start * fit_halves + anchor.length - box.start;
    return (pivot ? box.start : mirror) - box.length;
}

static int32_t kept_in(Span box, int32_t room) {
    int32_t last = room - fit_margin - box.length;
    if (last < fit_margin) {
        return room > box.length ? (room - box.length) / fit_halves : 0;
    }
    int32_t start = box.start < last ? box.start : last;
    return start < fit_margin ? fit_margin : start;
}

static SdkPoint moved(SdkPoint point, int32_t across, int32_t down) {
    int32_t left = (int32_t)sdk_left(point) + across;
    int32_t top = (int32_t)sdk_top(point) + down;
    return sdk_point(jui_unsigned_part(left), jui_unsigned_part(top));
}

bool jui_frame_overlay_rect(const JuiFrame *frame, uint32_t overlay, JuiRect *rect) {
    const JuiOverlay *lifted = &frame->overlays[overlay];
    bool whole = lifted->layer == sdk_overlay_anchored && lifted->placed != 0;
    if (lifted->boxed == 0 && !whole) {
        return false;
    }
    JuiRect own = {frame->point[lifted->node], frame->size[lifted->node]};
    *rect = lifted->box.size != 0 ? lifted->box : own;
    return true;
}

static void move_roots(JuiFrame *frame, JuiOverlay *lifted, JuiShift step, uint32_t width) {
    uint32_t node = lifted->node;
    lifted->box.point = moved(lifted->box.point, step.across, step.down);
    frame->size[node] = lifted->boxed != 0 ? frame->size[node] : lifted->box.size;
    frame->point[node] = moved(frame->point[node], step.across, step.down);
    for (uint32_t child = frame->first[node]; jui_frame_is_pane(frame, node) && child < frame->first[node] + frame->count[node]; child++) {
        frame->point[child] = moved(frame->point[child], step.across, step.down);
        frame->size[child] = sdk_size(context_min(sdk_width(frame->size[child]), width), sdk_height(frame->size[child]));
    }
}

static int32_t lesser(int32_t first, int32_t second) {
    return first < second ? first : second;
}

static int32_t fitted(Span box, Span anchor, int32_t room) {
    if (fits(box.start, box.length, room, 0)) {
        return box.start;
    }
    int32_t flip = flipped(box, anchor);
    return fits(flip, box.length, room, fit_margin) ? flip : kept_in(box, room);
}

static int32_t shortened(Span box, Span anchor, int32_t room, bool leaf) {
    int32_t before = flipped(box, anchor) + box.length - fit_margin;
    int32_t after = room - fit_margin - box.start;
    int32_t more = before > after ? before : after;
    if (box.length <= more || fits(box.start, box.length, room, 0)) {
        return box.length;
    }
    int32_t least = (int32_t)sdk_token(sdk_token_control_height) * (leaf ? 1 : fit_rows);
    return more < least ? lesser(box.length, room - fit_margin * fit_halves) : more;
}

static Span upright(const JuiEngine *engine, Span box, Span anchor, uint32_t pane) {
    int32_t room = (int32_t)sdk_height(engine->viewport);
    int32_t whole = box.length >= room ? room - fit_margin * fit_halves : box.length;
    box.length = pane != 0 ? shortened(box, anchor, room, pane == fit_halves) : whole;
    box.start = fitted(box, anchor, room);
    return box;
}

__attribute__((minsize)) void jui_frame_overlay_fit(JuiEngine *engine, uint32_t overlay) {
    JuiFrame *frame = &engine->frame;
    JuiOverlay *lifted = &frame->overlays[overlay];
    JuiRect box;
    if (lifted->layer != sdk_overlay_anchored || !jui_frame_overlay_rect(frame, overlay, &box) || lifted->caller >= frame->nodes) {
        return;
    }
    JuiShift from = jui_frame_origin(frame, lifted->caller);
    JuiShift shift = jui_frame_content_shift(frame, lifted->caller);
    Span wide = {(int32_t)sdk_left(box.point) - shift.across, (int32_t)sdk_width(box.size)};
    Span tall = {(int32_t)sdk_top(box.point) - shift.down, (int32_t)sdk_height(box.size)};
    uint32_t pane = jui_frame_is_pane(frame, lifted->node) ? (jui_frame_faced(frame, lifted->node) ? fit_halves : 1u) : 0;
    tall = upright(engine, tall, (Span){from.down, (int32_t)sdk_height(frame->size[lifted->caller])}, pane);
    int32_t bar = (uint32_t)tall.length < sdk_height(box.size) ? (int32_t)jui_scroll_bar_room(engine) : 0;
    wide.length += lifted->node > frame->first[lifted->caller] || jui_frame_faced(frame, lifted->node) ? bar : 0;
    wide.start = fitted(wide, (Span){from.across, (int32_t)sdk_width(frame->size[lifted->caller])}, (int32_t)sdk_width(engine->viewport));
    JuiShift step = {wide.start - (int32_t)sdk_left(box.point), tall.start - (int32_t)sdk_top(box.point)};
    lifted->box = (JuiRect){box.point, sdk_size(jui_unsigned_part(wide.length), jui_unsigned_part(tall.length))};
    move_roots(frame, lifted, step, jui_unsigned_part(wide.length - bar));
}

static bool across(uint32_t start, uint32_t length, uint32_t from, uint32_t span) {
    return start < from + span && from < start + length;
}

uint32_t jui_frame_overlay_over(const JuiFrame *frame, SdkPoint point, SdkSize size) {
    uint32_t found = jui_overlay_cap;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        JuiRect rect;
        bool above = frame->overlays[i].layer == sdk_overlay_anchored && jui_frame_overlay_rect(frame, i, &rect);
        if (above && across(sdk_left(point), sdk_width(size), sdk_left(rect.point), sdk_width(rect.size)) &&
            across(sdk_top(point), sdk_height(size), sdk_top(rect.point), sdk_height(rect.size))) {
            found = i;
        }
    }
    return found;
}

__attribute__((minsize)) uint32_t sdk_covered(SdkPoint point, SdkSize size) {
    return jui_frame_overlay_over(&context_engine()->frame, point, size) < jui_overlay_cap ? 1 : 0;
}
