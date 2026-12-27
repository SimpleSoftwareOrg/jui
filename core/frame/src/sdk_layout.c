#include "context.h"
#include "core/frame/names.h"
#include "core/frame/refuse.h"

#include <string.h>

enum {
    weight_limit = 1000
};

#ifdef JUI_FRAME_COST
uint32_t jui_frame_coordinate_overflows;
#endif

enum {
    pair = 2
};

typedef struct {
    uint32_t axis;
    uint32_t justify;
    uint32_t align;
    uint32_t gap;
    uint32_t from;
    uint32_t end;
} Stack;

typedef struct {
    uint32_t main;
    uint32_t cross;
    uint32_t weights;
    uint32_t count;
    uint32_t least;
    uint32_t free;
    uint32_t room;
} Content;

void sdk_constrain(SdkNode child, SdkSize max) {
    if (context_node(child)) {
        context_engine()->frame.max[child] = max;
    }
}

void sdk_scroller(SdkNode node, uint32_t axis) {
    if (!context_node(node)) {
        return;
    }
    JuiEngine *engine = context_engine();
    const JuiFrame *frame = &engine->frame;
    SdkSize max = frame->max[node];
    uint32_t width = sdk_width(max);
    uint32_t height = sdk_height(max);
    if (axis == sdk_axis_vertical) {
        for (uint32_t outer = node; height >= context_unbounded && outer != 0; height = sdk_height(frame->max[outer])) {
            outer = frame->parent[outer];
        }
        height = context_min(height, sdk_height(engine->viewport));
    } else {
        width = context_min(width, sdk_width(engine->viewport));
    }
    engine->frame.max[node] = sdk_size(width, height);
}

SdkSize sdk_child_size(SdkNode child) {
    return context_node(child) ? context_engine()->frame.size[child] : 0;
}

void sdk_place(SdkNode child, SdkPoint point, SdkSize size) {
    if (context_node(child)) {
        JuiFrame *frame = &context_engine()->frame;
        uint32_t overlay = jui_frame_overlay_of(frame, child);
        bool cut = sdk_top(point) + sdk_height(frame->size[child]) > sdk_height(context_engine()->viewport);
        frame->point[child] = point;
        frame->size[child] = size;
        if (overlay < jui_overlay_cap) {
            frame->overlays[overlay].placed = cut && frame->overlays[overlay].layer == sdk_overlay_modal ? 0 : 1;
        }
    }
}

bool jui_frame_in_flow(SdkNode child) {
    return !context_node(child) || jui_frame_overlay_of(&context_engine()->frame, child) == jui_overlay_cap;
}

void jui_frame_row(SdkNode child, uint32_t row) {
    uint8_t *kept = &context_engine()->frame.rows[child];
    *kept = 0;
    *kept |= row;
}

static uint32_t clip_number(const JuiFrame *frame, uint32_t node) {
    return frame->clip[node] & (jui_clip_layer - 1);
}

static JuiRect clip_of(const JuiEngine *engine, uint32_t node) {
    uint32_t clip = clip_number(&engine->frame, node);
    return clip != 0 ? engine->frame.clips[clip - 1] : (JuiRect){0, engine->viewport};
}

static JuiRect wider_in(JuiRect rect, JuiRect room) {
    uint32_t reach = sdk_token(sdk_token_gap);
    uint32_t least = sdk_left(room.point);
    uint32_t most = least + sdk_width(room.size);
    uint32_t left = sdk_left(rect.point);
    uint32_t right = left + sdk_width(rect.size);
    uint32_t first = left - context_min(reach, left - context_min(left, least));
    uint32_t last = right + context_min(reach, most - context_min(right, most));
    return (JuiRect){sdk_point(first, sdk_top(rect.point)), sdk_size(last - first, sdk_height(rect.size))};
}

static void widen_clip(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t clip = clip_number(frame, node);
    uint32_t owner = frame->parent[node];
    while (owner != jui_row_none && clip_number(frame, owner) == clip) {
        owner = frame->parent[owner];
    }
    if (clip == 0 || owner == jui_row_none) {
        return;
    }
    const JuiScroll *scroll = jui_frame_scroll_of(frame, owner);
    JuiRect *held = &frame->clips[clip - 1];
    JuiRect whole = {sdk_point(sdk_left(frame->point[owner]), sdk_top(held->point)), sdk_size(sdk_width(frame->size[owner]), sdk_height(held->size))};
    bool narrowed = sdk_width(held->size) + jui_scroll_bar_room(engine) < sdk_width(whole.size);
    if ((scroll == 0 || scroll->axis == sdk_axis_vertical) && held->point == whole.point && !narrowed) {
        *held = wider_in(whole, clip_of(engine, owner));
    }
}

JuiRect jui_frame_ground(SdkNode node, SdkPoint point, SdkSize size) {
    JuiEngine *engine = context_engine();
    widen_clip(engine, node);
    return wider_in((JuiRect){point, size}, clip_of(engine, node));
}

void sdk_clip(SdkNode node, SdkPoint point, SdkSize size) {
    JuiFrame *frame = &context_engine()->frame;
    if (!context_node(node)) {
        return;
    }
    if (frame->clip_count >= jui_clip_cap) {
        jui_frame_refuse(frame, jui_limit_marks, jui_clip_cap, node);
        return;
    }
    frame->clips[frame->clip_count].point = point;
    frame->clips[frame->clip_count].size = size;
    frame->clip_count++;
    frame->inner[node] = frame->clip_count | (frame->clip[node] & jui_clip_layer);
}

static void stack_of(uint32_t layout, Stack *stack) {
    stack->axis = layout >> sdk_stack_axis_shift & 1;
    stack->justify = layout >> sdk_stack_justify_shift & sdk_stack_field_mask;
    stack->align = layout >> sdk_stack_align_shift & sdk_stack_field_mask;
    stack->gap = sdk_token(layout >> sdk_stack_gap_shift);
    stack->from = 0;
    stack->end = 0;
}

static uint32_t main_of(SdkSize size, uint32_t axis) {
    return axis == sdk_axis_vertical ? sdk_height(size) : sdk_width(size);
}

static uint32_t cross_of(SdkSize size, uint32_t axis) {
    return axis == sdk_axis_vertical ? sdk_width(size) : sdk_height(size);
}

static SdkSize oriented(uint32_t main, uint32_t cross, uint32_t axis) {
#ifdef JUI_FRAME_COST
    if (main > sdk_pack_mask || cross > sdk_pack_mask) {
        jui_frame_coordinate_overflows++;
    }
#endif
    return axis == sdk_axis_vertical ? sdk_size(cross, main) : sdk_size(main, cross);
}

static uint32_t weight_of(SdkNode child) {
    bool left_out = context_node(child) && jui_frame_left_out(&context_engine()->frame, child);
    int32_t weight = left_out ? 0 : sdk_number(child, sdk_slot_weight);
    uint32_t value = 0;
    if (weight > 0 && weight <= weight_limit) {
        memcpy(&value, &weight, sizeof value);
    }
    return value;
}

static uint32_t floor_of(SdkNode child, uint32_t axis) {
    uint32_t least = sdk_token(sdk_token_control_height) * jui_weight_floor;
    if (axis == sdk_axis_horizontal) {
        least = context_node(child) ? sdk_width(context_engine()->frame.flow[child]) : 0;
    }
    return context_min(main_of(sdk_child_size(child), axis), least);
}

static uint32_t line_of(SdkNode child) {
    return context_node(child) ? sdk_height(context_engine()->frame.flow[child]) : 0;
}

static bool vacant(SdkNode child) {
    return sdk_child_size(child) == 0 && weight_of(child) == 0;
}

static void line_from(SdkNode node, const Stack *stack, uint32_t from, Stack *line) {
    uint32_t count = sdk_child_count(node);
    *line = *stack;
    line->from = from;
    line->end = from < count && line_of(sdk_child(node, from)) == line_of(sdk_child(node, count - 1)) ? count : from;
    while (line->end < count && line_of(sdk_child(node, line->end)) == line_of(sdk_child(node, from))) {
        line->end++;
    }
    if (line->justify == sdk_justify_space_between && from == 1 && count == pair) {
        line->justify = sdk_justify_end;
    }
}

static void content_of(SdkNode node, const Stack *stack, Content *content) {
    *content = (Content){0, 0, 0, 0, 0, 0, 0};
    for (uint32_t i = stack->from; i < stack->end; i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        uint32_t weight = weight_of(child);
        if ((size == 0 && weight == 0) || !jui_frame_in_flow(child)) {
            continue;
        }
        uint32_t least = weight > 0 ? floor_of(child, stack->axis) : 0;
        content->least += least;
        content->main += (weight > 0 ? least : main_of(size, stack->axis)) + (content->count > 0 ? stack->gap : 0);
        content->count++;
        content->cross = cross_of(size, stack->axis) > content->cross ? cross_of(size, stack->axis) : content->cross;
        content->weights += weight;
    }
}

static uint32_t last_line(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    return count > 0 ? line_of(sdk_child(node, count - 1)) : 0;
}

static void lines_content(SdkNode node, const Stack *stack, Content *all) {
    *all = (Content){0, 0, 0, 0, 0, 0, 0};
    Stack line;
    Content content;
    for (line_from(node, stack, 0, &line); line.from < line.end; line_from(node, stack, line.end, &line)) {
        content_of(node, &line, &content);
        all->main = content.main > all->main ? content.main : all->main;
        all->cross += (line.from > 0 ? stack->gap : 0) + content.cross;
        all->weights += content.weights;
    }
}

SdkSize sdk_stack_measure(SdkNode node, SdkSize max, uint32_t layout) {
    Stack stack;
    Content content;
    stack_of(layout, &stack);
    lines_content(node, &stack, &content);
    uint32_t max_main = main_of(max, stack.axis);
    uint32_t max_cross = cross_of(max, stack.axis);
    bool fill_main = max_main < context_unbounded && (stack.justify != sdk_justify_start || content.weights > 0);
    uint32_t main = fill_main ? max_main : context_min(content.main, max_main);
    uint32_t cross = context_min(content.cross, max_cross);
    return oriented(main, cross, stack.axis);
}

typedef struct {
    uint32_t lead;
    uint32_t between;
    uint32_t stretch;
} Spread;

enum {
    halves = 2
};

static uint32_t share(uint32_t total, uint32_t parts) {
    return parts > 0 ? total / parts : 0;
}

static uint32_t lead_of(uint32_t justify, uint32_t free, uint32_t count) {
    switch (justify) {
    case sdk_justify_center: return share(free, halves);
    case sdk_justify_end: return free;
    case sdk_justify_space_around: return share(free, count * halves);
    case sdk_justify_space_evenly: return share(free, count + 1);
    default: return 0;
    }
}

static uint32_t between_of(uint32_t justify, uint32_t free, uint32_t count) {
    switch (justify) {
    case sdk_justify_space_between: return share(free, count > 1 ? count - 1 : 0);
    case sdk_justify_space_around: return share(free, count);
    case sdk_justify_space_evenly: return share(free, count + 1);
    default: return 0;
    }
}

static void spread_of(const Stack *stack, uint32_t free, uint32_t count, Spread *spread) {
    spread->lead = lead_of(stack->justify, free, count);
    spread->between = stack->gap + between_of(stack->justify, free, count);
    spread->stretch = stack->justify == sdk_justify_stretch ? share(free, count) : 0;
}

static uint32_t cross_offset(uint32_t align, uint32_t room, uint32_t extent) {
    uint32_t spare = room > extent ? room - extent : 0;
    if (align == sdk_align_center) {
        return spare / halves;
    }
    return align == sdk_align_end ? spare : 0;
}

static void share_out(const Stack *stack, uint32_t room, Content *content, Spread *spread) {
    uint32_t free = room > content->main ? room - content->main : 0;
    content->free = free < context_unbounded ? free : 0;
    content->room = content->free + content->least;
    if (content->weights > 0) {
        *spread = (Spread){0, stack->gap, 0};
    } else {
        spread_of(stack, free, content->count, spread);
    }
}

static uint32_t extent_of(SdkNode child, uint32_t axis, Content *content) {
    uint32_t weight = weight_of(child);
    if (weight == 0) {
        return main_of(sdk_child_size(child), axis);
    }
    uint32_t least = floor_of(child, axis);
    uint32_t wanted = content->room * weight / content->weights;
    uint32_t more = context_min(wanted > least ? wanted - least : 0, content->free);
    content->free -= more;
    return least + more;
}

static uint32_t slack_of(uint32_t child) {
    return weight_of(child) > 0 ? 0 : sdk_width(sdk_child_size(child)) - floor_of(child, sdk_axis_horizontal);
}

static void break_lines(JuiFrame *frame, uint32_t node, uint32_t gap, uint32_t room) {
    uint32_t used = 0;
    uint32_t slack = 0;
    uint32_t line = 0;
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        frame->flow[child] = sdk_size(sdk_width(frame->flow[child]), line);
        if (!jui_frame_in_flow(child) || vacant(child)) {
            continue;
        }
        uint32_t own = slack_of(child);
        uint32_t wide = own + floor_of(child, sdk_axis_horizontal);
        uint32_t most = own > slack ? own : slack;
        bool fits = used == 0 || used + gap + wide <= room + most;
        line += fits ? 0 : 1;
        frame->flow[child] = sdk_size(sdk_width(frame->flow[child]), line);
        slack = fits ? most : own;
        used = fits && used > 0 ? used + gap + wide : wide;
    }
}

static uint32_t filler_of(const JuiFrame *frame, uint32_t node, const Stack *stack) {
    uint32_t filler = frame->first[node];
    uint32_t slack = 0;
    for (uint32_t child = frame->first[node] + stack->from; child < frame->first[node] + stack->end; child++) {
        if (jui_frame_in_flow(child) && slack_of(child) > slack) {
            filler = child;
            slack = slack_of(child);
        }
    }
    return filler;
}

static void share_line(JuiFrame *frame, uint32_t node, const Stack *stack) {
    Content content;
    Spread spread;
    content_of(node, stack, &content);
    uint32_t room = sdk_width(frame->max[node]);
    uint32_t over = content.main > room ? content.main - room : 0;
    uint32_t filler = over > 0 ? filler_of(frame, node, stack) : 0;
    share_out(stack, room, &content, &spread);
    for (uint32_t child = frame->first[node] + stack->from; child < frame->first[node] + stack->end; child++) {
        if (!jui_frame_in_flow(child)) {
            continue;
        }
        uint32_t wide = sdk_width(frame->size[child]);
        uint32_t given = extent_of(child, stack->axis, &content) - (child == filler ? context_min(over, slack_of(child)) : 0);
        if (given < wide) {
            frame->max[child] = sdk_size(given, sdk_height(frame->max[child]));
            frame->again[child] |= jui_round_again;
        }
    }
}

uint32_t jui_frame_row_width(const JuiFrame *frame, uint32_t node) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t width = 0;
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        width += !vacant(child) && jui_frame_in_flow(child) ? sdk_width(frame->size[child]) + gap : 0;
    }
    return width > 0 ? width - gap : 0;
}

void jui_frame_row_shares(JuiFrame *frame, uint32_t node, bool fits) {
    Stack stack;
    Stack line;
    stack_of(sdk_token_gap << sdk_stack_gap_shift, &stack);
    uint32_t room = sdk_width(frame->max[node]);
    if (room >= context_unbounded) {
        return;
    }
    if (!fits) {
        break_lines(frame, node, stack.gap, room);
    }
    for (line_from(node, &stack, 0, &line); line.from < line.end; line_from(node, &stack, line.end, &line)) {
        share_line(frame, node, &line);
    }
    frame->again[node] |= last_line(node) > 0 ? jui_round_again : 0;
}

static uint32_t place_child(SdkNode child, SdkPoint point, const Stack *stack, SdkSize room) {
    uint32_t extent = main_of(room, stack->axis);
    uint32_t wide = cross_of(room, stack->axis);
    uint32_t cross = stack->align == sdk_align_stretch ? wide : cross_of(sdk_child_size(child), stack->axis);
    uint32_t offset = cross_offset(stack->align, wide, cross);
    sdk_place(child, oriented(main_of(point, stack->axis), cross_of(point, stack->axis) + offset, stack->axis), oriented(extent, cross, stack->axis));
    return extent;
}

static void place_line(SdkNode node, SdkPoint point, SdkSize size, const Stack *stack) {
    Content content;
    Spread spread;
    content_of(node, stack, &content);
    share_out(stack, main_of(size, stack->axis), &content, &spread);
    uint32_t cursor = main_of(point, stack->axis) + spread.lead;
    for (uint32_t i = stack->from; i < stack->end; i++) {
        SdkNode child = sdk_child(node, i);
        SdkPoint start = oriented(cursor, cross_of(point, stack->axis), stack->axis);
        if (jui_frame_in_flow(child) && vacant(child)) {
            sdk_place(child, start, 0);
        } else if (jui_frame_in_flow(child)) {
            uint32_t extent = extent_of(child, stack->axis, &content) + spread.stretch;
            cursor += place_child(child, start, stack, oriented(extent, cross_of(size, stack->axis), stack->axis)) + spread.between;
        }
    }
}

static uint32_t stack_cross(SdkNode node, const Stack *line, uint32_t last, uint32_t room) {
    Content content;
    if (last == 0) {
        return room;
    }
    content_of(node, line, &content);
    return content.cross + room;
}

void sdk_stack_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t layout) {
    Stack stack;
    Stack line;
    Content content;
    stack_of(layout, &stack);
    uint32_t last = last_line(node);
    uint32_t room = cross_of(size, stack.axis);
    if (last > 0) {
        lines_content(node, &stack, &content);
    }
    uint32_t spare = last > 0 && room > content.cross ? (room - content.cross) / (last + 1) : 0;
    uint32_t top = cross_of(point, stack.axis);
    for (line_from(node, &stack, 0, &line); line.from < line.end; line_from(node, &stack, line.end, &line)) {
        uint32_t high = stack_cross(node, &line, last, last > 0 ? spare : room);
        place_line(node, oriented(main_of(point, stack.axis), top, stack.axis), oriented(main_of(size, stack.axis), high, stack.axis), &line);
        top += high + stack.gap;
    }
}
