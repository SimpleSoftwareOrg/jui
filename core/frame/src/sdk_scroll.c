#include "context.h"

#include "core/frame/panels.h"
#include "core/frame/refuse.h"
#include "core/host/host.h"

#include <string.h>

enum { both_sides = 2, both_axes = 2, halves = 2 };

static int64_t limited(int64_t value, int64_t low, int64_t high) {
    return value < low ? low : (value > high ? high : value);
}

uint32_t jui_low_half(uint64_t value) {
    uint32_t halves[sizeof value / sizeof(uint32_t)];
    memcpy(halves, &value, sizeof halves);
    return halves[0];
}

__attribute__((noinline)) int32_t jui_signed_part(int64_t value) {
    int64_t bounded = limited(value, -INT32_MAX, INT32_MAX);
    int32_t size = (int32_t)jui_low_half((uint64_t)(bounded < 0 ? -bounded : bounded));
    return bounded < 0 ? -size : size;
}

uint32_t jui_unsigned_part(int64_t value) {
    return jui_unsigned_of(value > 0 ? (uint64_t)value : 0);
}

uint32_t jui_unsigned_of(uint64_t value) {
    return jui_low_half(value < UINT32_MAX ? value : UINT32_MAX);
}

static int32_t shifted(int32_t total, int64_t value) {
    return jui_signed_part((int64_t)total + value);
}

static uint32_t moved_by(uint32_t place, int32_t shift) {
    return jui_unsigned_part(limited((int64_t)place + shift, 0, sdk_pack_mask));
}

JuiPlace jui_frame_place(const JuiFrame *frame, uint32_t node) {
    return (JuiPlace){frame->row[node], frame->item[node]};
}

bool jui_frame_stands_raw(const JuiFrame *frame, uint32_t node, uint32_t row, uint32_t item) {
    return frame->row[node] == row && frame->item[node] == item;
}

__attribute__((noinline)) uint32_t jui_scroll_limit(const JuiScroll *scroll) {
    uint32_t view = context_along(scroll->rect.size, scroll->axis);
    return scroll->content > view ? scroll->content - view : 0;
}

static uint32_t along_start(JuiRect rect, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_left(rect.point) : sdk_top(rect.point);
}

uint32_t jui_frame_reach(const JuiFrame *frame, uint32_t node, uint32_t axis) {
    uint32_t start = along_start((JuiRect){frame->point[node], 0}, axis);
    uint32_t reach = 0;
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        uint32_t end = along_start((JuiRect){frame->point[child], 0}, axis) + context_along(frame->size[child], axis);
        bool flowed = frame->size[child] != 0 && !jui_frame_hidden(frame, child) && jui_frame_overlay_of(frame, child) == jui_overlay_cap;
        reach = flowed && end > start + reach ? end - start : reach;
    }
    return reach;
}

static bool scroll_room(JuiFrame *frame, uint32_t node) {
    bool full = frame->scroll_count + frame->rows_count >= jui_scroll_cap;
    if (full && node < frame->nodes) {
        jui_frame_refuse(frame, jui_limit_scrolls, jui_scroll_cap, node);
    }
    return !full && node < frame->nodes;
}

JuiScroll *jui_frame_scroll_add(JuiFrame *frame, uint32_t node, JuiRect rect, uint32_t axis) {
    if (!scroll_room(frame, node)) {
        return 0;
    }
    JuiScroll *scroll = &frame->scrolls[frame->scroll_count];
    scroll->node = node;
    scroll->rect = rect;
    scroll->axis = axis == sdk_axis_horizontal ? sdk_axis_horizontal : sdk_axis_vertical;
    scroll->content = 0;
    scroll->remainder = 0;
    scroll->row = 0;
    scroll->whole = 0;
    frame->scroll_count++;
    return scroll;
}

static int32_t whole_pixels(int32_t fine) {
    return (fine + jui_pointer_unit / halves) & -jui_pointer_unit;
}

void jui_frame_scroll_clamp(JuiEngine *engine, JuiScroll *scroll) {
    const JuiFrame *frame = &engine->frame;
    uint32_t place = frame->shift[scroll->node];
    scroll->offset = context_min(jui_frame_scrolled(engine, scroll->node), jui_scroll_limit(scroll));
    scroll->remainder += scroll->offset > place ? scroll->offset - place : 0;
    bool same = jui_frame_stands(frame, scroll->node, engine->drag.place);
    scroll->over = same ? engine->drag.over : 0;
    scroll->fine = same && (engine->drag.pressed || engine->drag.gliding) ? whole_pixels(engine->drag.fine) : 0;
    if (scroll->fine < 0 ? scroll->offset == 0 : scroll->offset >= jui_scroll_limit(scroll)) {
        scroll->fine = 0;
    }
    jui_frame_scroll_to(engine, scroll->node, scroll->offset);
}

JuiScroll *jui_frame_scroll_register(JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t axis) {
    JuiScroll *scroll = jui_frame_scroll_add(&engine->frame, node, rect, axis);
    if (scroll != 0) {
        uint32_t own = context_along(engine->frame.size[node], scroll->axis);
        scroll->content = own > context_along(rect.size, scroll->axis) ? own : jui_frame_reach(&engine->frame, node, scroll->axis);
        jui_frame_scroll_clamp(engine, scroll);
    }
    return scroll;
}

void sdk_scroll(SdkNode node, SdkPoint point, SdkSize size, uint32_t axis) {
    JuiRect rect = {point, size};
    JuiEngine *engine = context_engine();
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &engine->frame;
    JuiRect own = {frame->point[node], frame->size[node]};
    frame->point[node] = point;
    frame->size[node] = size;
    const JuiScroll *scroll = jui_frame_scroll_register(engine, node, rect, axis);
    if (scroll != 0 && jui_scroll_limit(scroll) > 0) {
        sdk_clip(node, point, size);
    }
    frame->point[node] = own.point;
    frame->size[node] = own.size;
}

uint32_t sdk_held(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    bool moves = engine->drag.pressed || engine->drag.gliding || engine->drag.springing;
    bool rows = moves && jui_frame_stands(&engine->frame, node, engine->drag.place);
    return rows || (engine->drag.held && jui_frame_stands(&engine->frame, node, engine->press.place)) ? 1 : 0;
}

const JuiScroll *jui_frame_scroll_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        if (frame->scrolls[i].node == node) {
            return &frame->scrolls[i];
        }
    }
    return 0;
}

static bool encloses(const JuiFrame *frame, const JuiScroll *scroll, uint32_t node) {
    if (scroll->node == node) {
        return scroll->whole != 0;
    }
    for (uint32_t depth = 0; node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        if (jui_frame_overlay_of(frame, node) < jui_overlay_cap) {
            return false;
        }
        node = frame->parent[node];
        if (node == scroll->node) {
            return true;
        }
    }
    return false;
}

JuiShift jui_frame_shift(const JuiFrame *frame, uint32_t node, bool own, int32_t unit) {
    JuiShift shift = {0, 0};
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        int64_t moved = ((int64_t)scroll->remainder + scroll->over) * unit + (unit != jui_shift_css ? scroll->fine * jui_shift_fine : 0);
        if (moved == 0 || (scroll->node == node && !own) || !encloses(frame, scroll, node)) {
            continue;
        }
        bool across = scroll->axis == sdk_axis_horizontal;
        shift.across = shifted(shift.across, across ? moved : 0);
        shift.down = shifted(shift.down, across ? 0 : moved);
    }
    return shift;
}

JuiShift jui_frame_content_shift(const JuiFrame *frame, uint32_t node) {
    return jui_frame_shift(frame, node, true, jui_shift_css);
}

JuiShift jui_frame_outer_shift(const JuiFrame *frame, uint32_t node) {
    return jui_frame_shift(frame, node, false, jui_shift_css);
}

__attribute__((minsize)) JuiShift jui_frame_origin(const JuiFrame *frame, uint32_t node) {
    node = jui_frame_host(frame, node);
    JuiShift shift = jui_frame_content_shift(frame, node);
    JuiShift origin = {(int32_t)sdk_left(frame->point[node]) - shift.across, (int32_t)sdk_top(frame->point[node]) - shift.down};
    return origin;
}

static bool inside(JuiRect rect, SdkPoint point) {
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    return left >= sdk_left(rect.point) && top >= sdk_top(rect.point) && left - sdk_left(rect.point) < sdk_width(rect.size) &&
           top - sdk_top(rect.point) < sdk_height(rect.size);
}

static SdkPoint shifted_point(const JuiFrame *frame, uint32_t node, SdkPoint point, bool own) {
    JuiShift shift = jui_frame_shift(frame, node, own, jui_shift_css);
    return sdk_point(moved_by(sdk_left(point), shift.across), moved_by(sdk_top(point), shift.down));
}

static bool apart(uint32_t place, uint32_t length, uint32_t view, uint32_t room) {
    return place - view + length >= room + length;
}

static bool passed(JuiRect view, JuiRect rect, const uint32_t *moved) {
    uint32_t left = sdk_left(rect.point) - moved[sdk_axis_horizontal];
    uint32_t top = sdk_top(rect.point) - moved[sdk_axis_vertical];
    return apart(left, sdk_width(rect.size), sdk_left(view.point), sdk_width(view.size)) ||
           apart(top, sdk_height(rect.size), sdk_top(view.point), sdk_height(view.size));
}

bool jui_frame_unseen_raw(const JuiFrame *frame, uint32_t node, SdkPoint point, SdkSize size) {
    JuiRect rect = {point, size};
    uint32_t moved[both_axes] = {0, 0};
    bool unseen = false;
    for (uint32_t depth = 0; depth < jui_frame_level_cap && !unseen && jui_frame_overlay_of(frame, node) >= jui_overlay_cap; depth++) {
        node = frame->parent[node];
        const JuiScroll *scroll = jui_frame_scroll_of(frame, node);
        if (node >= frame->nodes) {
            return false;
        }
        if (scroll != 0) {
            moved[scroll->axis] += scroll->remainder + (uint32_t)scroll->over;
            unseen = passed(scroll->rect, rect, moved);
        }
    }
    return unseen;
}

static bool seen_through(const JuiFrame *frame, uint32_t node, SdkPoint point) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (encloses(frame, scroll, node) && !inside(scroll->rect, shifted_point(frame, scroll->node, point, false))) {
            return false;
        }
    }
    return true;
}

typedef struct {
    int32_t start;
    int32_t end;
} Span;

static Span span_cut(Span span, uint32_t start, uint32_t length, int32_t moved) {
    int32_t first = (int32_t)start - moved;
    int32_t last = first + (int32_t)length;
    return (Span){span.start > first ? span.start : first, span.end < last ? span.end : last};
}

static void cut(Span *spans, JuiRect rect, JuiShift shift) {
    spans[0] = span_cut(spans[0], sdk_left(rect.point), sdk_width(rect.size), shift.across);
    spans[1] = span_cut(spans[1], sdk_top(rect.point), sdk_height(rect.size), shift.down);
}

bool jui_frame_shown_rect(const JuiFrame *frame, uint32_t node, JuiRect *rect) {
    Span spans[both_axes] = {{0, sdk_pack_mask}, {0, sdk_pack_mask}};
    cut(spans, *rect, jui_frame_content_shift(frame, node));
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (encloses(frame, scroll, node)) {
            cut(spans, scroll->rect, jui_frame_outer_shift(frame, scroll->node));
        }
    }
    if (spans[0].end <= spans[0].start || spans[1].end <= spans[1].start) {
        return false;
    }
    rect->point = sdk_point((uint32_t)spans[0].start, (uint32_t)spans[1].start);
    rect->size = sdk_size((uint32_t)(spans[0].end - spans[0].start), (uint32_t)(spans[1].end - spans[1].start));
    return true;
}

bool jui_frame_content_point(const JuiFrame *frame, uint32_t node, SdkPoint point, SdkPoint *inner) {
    *inner = shifted_point(frame, node, point, true);
    return seen_through(frame, node, point);
}

bool jui_scroll_point(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point, SdkPoint *inner) {
    *inner = shifted_point(frame, scroll->node, point, false);
    return seen_through(frame, scroll->node, point) && inside(scroll->rect, *inner);
}

static uint32_t across_end(JuiRect rect, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_top(rect.point) + sdk_height(rect.size) : sdk_left(rect.point) + sdk_width(rect.size);
}

bool jui_scroll_thumb(const JuiEngine *engine, const JuiScroll *scroll, JuiThumb *thumb) {
    uint32_t view = context_along(scroll->rect.size, scroll->axis);
    uint32_t room = jui_scroll_limit(scroll);
    if (room == 0 || view <= jui_scroll_bar_inset * both_sides) {
        return false;
    }
    uint32_t track = view - jui_scroll_bar_inset * both_sides;
    uint32_t share = track * view / scroll->content;
    uint32_t floor = engine->preferences_record.scroll == records_scroll_desktop ? jui_scroll_bar_least : jui_scroll_bar_least_touch;
    uint32_t least = track < floor ? track : floor;
    uint32_t length = share < least ? least : share;
    uint32_t travel = track - length;
    uint32_t offset = scroll->offset < room ? scroll->offset : room;
    thumb->track_start = along_start(scroll->rect, scroll->axis) + jui_scroll_bar_inset;
    thumb->track = track;
    thumb->length = length;
    thumb->start = thumb->track_start + jui_unsigned_of((uint64_t)travel * offset / room);
    thumb->edge = across_end(scroll->rect, scroll->axis) - jui_scroll_bar_inset;
    return true;
}

static uint64_t apart_in_time(uint64_t now, uint64_t time) {
    return now > time ? now - time : 0;
}

static uint64_t since(const JuiEngine *engine, uint64_t time) {
    return apart_in_time(engine->clock, time);
}

static bool bar_moving(const JuiDrag *drag) {
    return drag->dragging || drag->gliding || drag->springing || drag->thumb || drag->bar_hold;
}

static uint32_t faded(uint64_t part, uint32_t whole, uint32_t level) {
    return part >= whole ? level : jui_low_half(part) * level / whole;
}

static uint64_t bar_lasts(const JuiEngine *engine) {
    bool instant = engine->preferences_record.motion == records_motion_reduced;
    return instant ? jui_scroll_bar_still_us : jui_scroll_bar_still_us + jui_scroll_bar_fade_us;
}

uint32_t jui_scroll_bar_room(const JuiEngine *engine) {
    bool desktop = engine->preferences_record.scroll == records_scroll_desktop;
    return desktop ? jui_host_token(sdk_token_scrollbar_size) + jui_scroll_bar_inset : 0;
}

uint32_t jui_scroll_bar_shown(const JuiEngine *engine, const JuiScroll *scroll, uint64_t time) {
    const JuiDrag *drag = &engine->drag;
    if (engine->preferences_record.scroll == records_scroll_desktop) {
        return jui_scroll_bar_opaque;
    }
    if (!drag->bar_seen || !jui_frame_stands(&engine->frame, scroll->node, drag->moved)) {
        return 0;
    }
    bool instant = engine->preferences_record.motion == records_motion_reduced;
    uint32_t level = instant ? jui_scroll_bar_opaque : faded(apart_in_time(time, drag->shown_at), jui_scroll_bar_appear_us, jui_scroll_bar_opaque);
    uint64_t idle = apart_in_time(time, drag->moved_at);
    if (bar_moving(drag) || idle < jui_scroll_bar_still_us) {
        return level;
    }
    uint64_t end = jui_scroll_bar_still_us + jui_scroll_bar_fade_us;
    return instant || idle >= end ? 0 : faded(end - idle, jui_scroll_bar_fade_us, level);
}

bool jui_scroll_bar_fading(const JuiEngine *engine) {
    const JuiDrag *drag = &engine->drag;
    bool touch = engine->preferences_record.scroll != records_scroll_desktop;
    return drag->bar_hold || drag->bar_wide_moving || (touch && drag->bar_seen && since(engine, drag->moved_at) < bar_lasts(engine));
}

uint64_t jui_scroll_bar_wake(const JuiEngine *engine) {
    const JuiDrag *drag = &engine->drag;
    if (drag->bar_wide_moving) {
        return engine->clock;
    }
    uint64_t due = drag->bar_hold ? drag->bar_hold_at : drag->moved_at + jui_scroll_bar_still_us;
    if (!drag->bar_hold) {
        if (!jui_scroll_bar_fading(engine) || bar_moving(drag)) {
            return UINT64_MAX;
        }
        if (bar_lasts(engine) != jui_scroll_bar_still_us && since(engine, drag->shown_at) < jui_scroll_bar_appear_us) {
            return engine->clock;
        }
    }
    return due > engine->clock ? due : engine->clock;
}
