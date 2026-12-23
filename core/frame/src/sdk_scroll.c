#include "context.h"
#include "core/host/host.h"

static uint32_t saturated_add(uint32_t total, uint32_t value) {
    return value > UINT32_MAX - total ? UINT32_MAX : total + value;
}

static uint32_t saturated_product(uint32_t count, uint32_t extent) {
    return extent > 0 && count > UINT32_MAX / extent ? UINT32_MAX : count * extent;
}

enum { signed_bits = 31, unsigned_bits = 32, both_sides = 2, both_axes = 2 };

static int64_t limited(int64_t value, int64_t low, int64_t high) {
    return value < low ? low : (value > high ? high : value);
}

int32_t jui_signed_part(int64_t value) {
    int64_t rest = limited(value < 0 ? -value : value, 0, INT32_MAX);
    int32_t result = 0;
    for (uint32_t bit = signed_bits; bit > 0; bit--) {
        int64_t weight = (int64_t)1 << (bit - 1);
        if (rest >= weight) {
            result |= (int32_t)1 << (bit - 1);
            rest -= weight;
        }
    }
    return value < 0 ? -result : result;
}

uint32_t jui_unsigned_part(int64_t value) {
    int64_t rest = limited(value, 0, UINT32_MAX);
    uint32_t result = 0;
    for (uint32_t bit = unsigned_bits; bit > 0; bit--) {
        int64_t weight = (int64_t)1 << (bit - 1);
        if (rest >= weight) {
            result |= (uint32_t)1 << (bit - 1);
            rest -= weight;
        }
    }
    return result;
}

uint32_t jui_unsigned_of(uint64_t value) {
    uint64_t rest = value < UINT32_MAX ? value : UINT32_MAX;
    uint32_t result = 0;
    for (uint32_t bit = unsigned_bits; bit > 0; bit--) {
        uint64_t weight = (uint64_t)1 << (bit - 1);
        if (rest >= weight) {
            result |= (uint32_t)1 << (bit - 1);
            rest -= weight;
        }
    }
    return result;
}

static int32_t shifted(int32_t total, int64_t value) {
    return jui_signed_part((int64_t)total + value);
}

static uint32_t moved_by(uint32_t place, int32_t shift) {
    return jui_unsigned_part(limited((int64_t)place + shift, 0, sdk_pack_mask));
}

static uint32_t along(SdkSize size, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_width(size) : sdk_height(size);
}

static uint32_t listed_content(const JuiEngine *engine, JuiBytes children) {
    uint32_t total = 0;
    uint32_t slot = 0;
    for (uint32_t i = 0; jui_children_at(children, i, &slot); i++) {
        total = saturated_add(total, jui_component_extent(&engine->tables, jui_component_row(&engine->tables, slot)));
    }
    return total;
}

static uint32_t content_of(const JuiEngine *engine, uint32_t node) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return listed_content(engine, children);
    }
    uint32_t list = jui_data_find(&engine->data, engine->frame.context[node], path);
    uint32_t extent = jui_component_extent(&engine->tables, jui_component_row(&engine->tables, template_slot));
    return saturated_product(jui_data_count(&engine->data, list), extent);
}

JuiPlace jui_frame_place(const JuiFrame *frame, uint32_t node) {
    return (JuiPlace){frame->row[node], frame->item[node]};
}

bool jui_frame_stands(const JuiFrame *frame, uint32_t node, JuiPlace place) {
    return frame->row[node] == place.row && frame->item[node] == place.item;
}

uint32_t jui_scroll_limit(const JuiScroll *scroll) {
    uint32_t view = along(scroll->rect.size, scroll->axis);
    return scroll->content > view ? scroll->content - view : 0;
}

static uint32_t scroll_content(const JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t axis) {
    uint32_t own = along(engine->frame.size[node], axis);
    bool grown = own > along(rect.size, axis);
    return grown ? own : content_of(engine, node);
}

void jui_frame_scroll_register(JuiEngine *engine, uint32_t node, JuiRect rect, uint32_t axis) {
    JuiFrame *frame = &engine->frame;
    if (node >= frame->nodes || frame->scroll_count >= jui_scroll_cap) {
        frame->refused += node < frame->nodes ? 1 : 0;
        return;
    }
    JuiScroll *scroll = &frame->scrolls[frame->scroll_count];
    scroll->node = node;
    scroll->rect = rect;
    scroll->axis = axis == sdk_axis_horizontal ? sdk_axis_horizontal : sdk_axis_vertical;
    scroll->content = scroll_content(engine, node, rect, scroll->axis);
    uint32_t kept = jui_frame_scrolled(engine, node);
    scroll->offset = context_min(kept, jui_scroll_limit(scroll));
    scroll->remainder = scroll->offset > frame->shift[node] ? scroll->offset - frame->shift[node] : 0;
    scroll->over = jui_frame_stands(frame, node, engine->drag.place) ? engine->drag.over : 0;
    if (scroll->offset != kept) {
        jui_frame_scroll_to(engine, node, scroll->offset);
    }
    frame->scroll_count++;
}

void sdk_scroll(SdkNode node, SdkPoint point, SdkSize size, uint32_t axis) {
    JuiRect rect = {point, size};
    if (context_node(node)) {
        sdk_clip(node, point, size);
        jui_frame_scroll_register(context_engine(), node, rect, axis);
    }
}

const JuiScroll *jui_frame_scroll_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        if (frame->scrolls[i].node == node) {
            return &frame->scrolls[i];
        }
    }
    return 0;
}

static bool encloses(const JuiFrame *frame, uint32_t outer, uint32_t node) {
    for (uint32_t depth = 0; node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        if (jui_frame_overlay_of(frame, node) < jui_overlay_cap) {
            return false;
        }
        node = frame->parent[node];
        if (node == outer) {
            return true;
        }
    }
    return false;
}

JuiShift jui_frame_content_shift(const JuiFrame *frame, uint32_t node) {
    JuiShift shift = {0, 0};
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if ((scroll->remainder == 0 && scroll->over == 0) || !encloses(frame, scroll->node, node)) {
            continue;
        }
        bool across = scroll->axis == sdk_axis_horizontal;
        int64_t moved = (int64_t)scroll->remainder + scroll->over;
        shift.across = shifted(shift.across, across ? moved : 0);
        shift.down = shifted(shift.down, across ? 0 : moved);
    }
    return shift;
}

JuiShift jui_frame_origin(const JuiFrame *frame, uint32_t node) {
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

static SdkPoint shifted_point(const JuiFrame *frame, uint32_t node, SdkPoint point) {
    JuiShift shift = jui_frame_content_shift(frame, node);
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

bool jui_frame_unseen(const JuiFrame *frame, uint32_t node, JuiRect rect) {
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
        if (encloses(frame, scroll->node, node) && !inside(scroll->rect, shifted_point(frame, scroll->node, point))) {
            return false;
        }
    }
    return true;
}

bool jui_frame_content_point(const JuiFrame *frame, uint32_t node, SdkPoint point, SdkPoint *inner) {
    *inner = shifted_point(frame, node, point);
    return seen_through(frame, node, point);
}

bool jui_scroll_point(const JuiFrame *frame, const JuiScroll *scroll, SdkPoint point, SdkPoint *inner) {
    bool seen = jui_frame_content_point(frame, scroll->node, point, inner);
    return seen && inside(scroll->rect, *inner);
}

static uint32_t across_end(JuiRect rect, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_top(rect.point) + sdk_height(rect.size) : sdk_left(rect.point) + sdk_width(rect.size);
}

static uint32_t along_start(JuiRect rect, uint32_t axis) {
    return axis == sdk_axis_horizontal ? sdk_left(rect.point) : sdk_top(rect.point);
}

bool jui_scroll_thumb(const JuiScroll *scroll, JuiThumb *thumb) {
    uint32_t view = along(scroll->rect.size, scroll->axis);
    uint32_t room = jui_scroll_limit(scroll);
    if (room == 0 || view <= jui_scroll_bar_inset * both_sides) {
        return false;
    }
    uint32_t track = view - jui_scroll_bar_inset * both_sides;
    uint64_t share = (uint64_t)track * view / scroll->content;
    uint32_t least = track < jui_scroll_bar_least ? track : jui_scroll_bar_least;
    uint32_t length = share < least ? least : jui_unsigned_of(share);
    uint32_t travel = track - length;
    uint32_t offset = scroll->offset < room ? scroll->offset : room;
    thumb->track_start = along_start(scroll->rect, scroll->axis) + jui_scroll_bar_inset;
    thumb->track = track;
    thumb->length = length;
    thumb->start = thumb->track_start + jui_unsigned_of((uint64_t)travel * offset / room);
    thumb->edge = across_end(scroll->rect, scroll->axis) - jui_scroll_bar_inset;
    return true;
}

static uint64_t since(const JuiEngine *engine, uint64_t time) {
    return engine->clock > time ? engine->clock - time : 0;
}

static bool bar_moving(const JuiDrag *drag) {
    return drag->dragging || drag->gliding || drag->springing || drag->thumb || drag->bar_hold;
}

static uint32_t faded(uint64_t part, uint64_t whole, uint32_t level) {
    return part >= whole ? level : jui_unsigned_of(part * level / whole);
}

static uint64_t bar_lasts(const JuiEngine *engine) {
    bool instant = engine->preferences_record.motion == records_motion_reduced;
    return instant ? jui_scroll_bar_still_us : jui_scroll_bar_still_us + jui_scroll_bar_fade_us;
}

uint32_t jui_scroll_bar_room(const JuiEngine *engine) {
    bool desktop = engine->preferences_record.scroll == records_scroll_desktop;
    return desktop ? jui_host_token(sdk_token_scrollbar_size) + jui_scroll_bar_inset : 0;
}

uint32_t jui_scroll_bar_shown(const JuiEngine *engine, const JuiScroll *scroll) {
    const JuiDrag *drag = &engine->drag;
    if (engine->preferences_record.scroll == records_scroll_desktop) {
        return jui_scroll_bar_opaque;
    }
    if (!drag->bar_seen || !jui_frame_stands(&engine->frame, scroll->node, drag->moved)) {
        return 0;
    }
    bool instant = engine->preferences_record.motion == records_motion_reduced;
    uint32_t level = instant ? jui_scroll_bar_opaque : faded(since(engine, drag->shown_at), jui_scroll_bar_appear_us, jui_scroll_bar_opaque);
    uint64_t idle = since(engine, drag->moved_at);
    if (bar_moving(drag) || idle < jui_scroll_bar_still_us) {
        return level;
    }
    uint64_t left = jui_scroll_bar_still_us + jui_scroll_bar_fade_us > idle ? jui_scroll_bar_still_us + jui_scroll_bar_fade_us - idle : 0;
    return instant ? 0 : faded(left, jui_scroll_bar_fade_us, level);
}

bool jui_scroll_bar_fading(const JuiEngine *engine) {
    const JuiDrag *drag = &engine->drag;
    bool touch = engine->preferences_record.scroll != records_scroll_desktop;
    return drag->bar_hold || (touch && drag->bar_seen && since(engine, drag->moved_at) < bar_lasts(engine));
}

uint64_t jui_scroll_bar_wake(const JuiEngine *engine) {
    const JuiDrag *drag = &engine->drag;
    if (drag->bar_hold || !jui_scroll_bar_fading(engine)) {
        return UINT64_MAX;
    }
    if (bar_lasts(engine) != jui_scroll_bar_still_us && since(engine, drag->shown_at) < jui_scroll_bar_appear_us) {
        return engine->clock;
    }
    uint64_t fade = drag->moved_at + jui_scroll_bar_still_us;
    return bar_moving(drag) ? UINT64_MAX : (fade > engine->clock ? fade : engine->clock);
}
