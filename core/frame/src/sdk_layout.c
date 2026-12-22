#include "context.h"

#include <string.h>

enum {
    weight_limit = 1000
};

#ifdef JUI_FRAME_COST
uint32_t jui_frame_coordinate_overflows;
#endif

typedef struct {
    uint32_t axis;
    uint32_t justify;
    uint32_t align;
    uint32_t gap;
} Stack;

typedef struct {
    uint32_t main;
    uint32_t cross;
    uint32_t weights;
    uint32_t count;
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
    SdkSize max = engine->frame.max[node];
    uint32_t width = sdk_width(max);
    uint32_t height = sdk_height(max);
    if (axis == sdk_axis_vertical) {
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
        frame->point[child] = point;
        frame->size[child] = size;
        if (overlay < jui_overlay_cap) {
            frame->overlays[overlay].placed = 1;
        }
    }
}

static bool in_flow(SdkNode child) {
    return !context_node(child) || jui_frame_overlay_of(&context_engine()->frame, child) == jui_overlay_cap;
}

void sdk_clip(SdkNode node, SdkPoint point, SdkSize size) {
    JuiFrame *frame = &context_engine()->frame;
    if (!context_node(node) || frame->clip_count >= jui_clip_cap) {
        return;
    }
    frame->clips[frame->clip_count].point = point;
    frame->clips[frame->clip_count].size = size;
    frame->clip_count++;
    frame->inner[node] = frame->clip_count | (frame->clip[node] & jui_clip_layer);
}

static Stack stack_of(uint32_t layout) {
    Stack stack;
    stack.axis = layout >> sdk_stack_axis_shift & 1;
    stack.justify = layout >> sdk_stack_justify_shift & sdk_stack_field_mask;
    stack.align = layout >> sdk_stack_align_shift & sdk_stack_field_mask;
    stack.gap = sdk_token(layout >> sdk_stack_gap_shift);
    return stack;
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

static bool vacant(SdkNode child) {
    return sdk_child_size(child) == 0 && weight_of(child) == 0;
}

static Content content_of(SdkNode node, Stack stack) {
    Content content = {0, 0, 0, 0};
    uint32_t count = sdk_child_count(node);
    for (uint32_t i = 0; i < count; i++) {
        SdkNode child = sdk_child(node, i);
        if (!in_flow(child) || vacant(child)) {
            continue;
        }
        SdkSize size = sdk_child_size(child);
        content.main += (weight_of(child) > 0 ? 0 : main_of(size, stack.axis)) + (content.count > 0 ? stack.gap : 0);
        content.count++;
        content.cross = cross_of(size, stack.axis) > content.cross ? cross_of(size, stack.axis) : content.cross;
        content.weights += weight_of(child);
    }
    return content;
}

static void remember_extent(SdkNode node, Stack stack) {
    JuiEngine *engine = context_engine();
    uint32_t first = engine->frame.first[node];
    for (uint32_t child = first; child < first + engine->frame.count[node]; child++) {
        jui_component_set_extent(&engine->tables, engine->frame.row[child], main_of(engine->frame.size[child], stack.axis) + stack.gap);
    }
}

SdkSize sdk_stack_measure(SdkNode node, SdkSize max, uint32_t layout) {
    Stack stack = stack_of(layout);
    Content content = content_of(node, stack);
    uint32_t max_main = main_of(max, stack.axis);
    uint32_t max_cross = cross_of(max, stack.axis);
    bool fill_main = max_main < context_unbounded && (stack.justify != sdk_justify_start || content.weights > 0);
    uint32_t main = fill_main ? max_main : context_min(content.main, max_main);
    uint32_t cross = context_min(content.cross, max_cross);
    if (context_node(node)) {
        remember_extent(node, stack);
    }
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

static Spread spread_of(Stack stack, uint32_t free, uint32_t count) {
    Spread spread = {lead_of(stack.justify, free, count), stack.gap + between_of(stack.justify, free, count), 0};
    spread.stretch = stack.justify == sdk_justify_stretch ? share(free, count) : 0;
    return spread;
}

static uint32_t cross_offset(uint32_t align, uint32_t room, uint32_t extent) {
    uint32_t spare = room > extent ? room - extent : 0;
    if (align == sdk_align_center) {
        return spare / halves;
    }
    return align == sdk_align_end ? spare : 0;
}

static uint32_t weighted_extra(SdkNode child, uint32_t free, uint32_t weights) {
    uint32_t bounded = free < context_unbounded ? free : 0;
    return weights > 0 ? bounded * weight_of(child) / weights : 0;
}

void sdk_stack_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t layout) {
    Stack stack = stack_of(layout);
    Content content = content_of(node, stack);
    uint32_t free = main_of(size, stack.axis) > content.main ? main_of(size, stack.axis) - content.main : 0;
    Spread spread = content.weights > 0 ? (Spread){0, stack.gap, 0} : spread_of(stack, free, content.count);
    uint32_t cursor = main_of(point, stack.axis) + spread.lead;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize own = in_flow(child) && !vacant(child) ? sdk_child_size(child) : sdk_pack_mask;
        uint32_t extent = weight_of(child) > 0 ? weighted_extra(child, free, content.weights) : main_of(own, stack.axis) + spread.stretch;
        uint32_t cross = stack.align == sdk_align_stretch ? cross_of(size, stack.axis) : cross_of(own, stack.axis);
        uint32_t offset = cross_offset(stack.align, cross_of(size, stack.axis), cross);
        if (own != sdk_pack_mask) {
            sdk_place(child, oriented(cursor, cross_of(point, stack.axis) + offset, stack.axis), oriented(extent, cross, stack.axis));
            cursor += extent + spread.between;
        } else if (in_flow(child)) {
            sdk_place(child, oriented(cursor, cross_of(point, stack.axis), stack.axis), 0);
        }
    }
}
