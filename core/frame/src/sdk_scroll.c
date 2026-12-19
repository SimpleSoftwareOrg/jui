#include "context.h"

static uint32_t saturated_add(uint32_t total, uint32_t value) {
    return value > UINT32_MAX - total ? UINT32_MAX : total + value;
}

static uint32_t saturated_product(uint32_t count, uint32_t extent) {
    return extent > 0 && count > UINT32_MAX / extent ? UINT32_MAX : count * extent;
}

enum { signed_bits = 31, unsigned_bits = 32 };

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

uint32_t jui_scroll_limit(const JuiScroll *scroll) {
    uint32_t view = along(scroll->rect.size, scroll->axis);
    return scroll->content > view ? scroll->content - view : 0;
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
    scroll->content = content_of(engine, node);
    uint32_t state = jui_component_state(&engine->tables, frame->row[node]);
    scroll->offset = context_min(state, jui_scroll_limit(scroll));
    scroll->remainder = scroll->offset > frame->shift[node] ? scroll->offset - frame->shift[node] : 0;
    scroll->over = engine->drag.row == frame->row[node] ? engine->drag.over : 0;
    if (scroll->offset != state) {
        jui_component_set_state(&engine->tables, frame->row[node], scroll->offset);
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

static bool inside(JuiRect rect, SdkPoint point) {
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    return left >= sdk_left(rect.point) && top >= sdk_top(rect.point) && left - sdk_left(rect.point) < sdk_width(rect.size) &&
           top - sdk_top(rect.point) < sdk_height(rect.size);
}

static bool seen_through(const JuiFrame *frame, uint32_t node, SdkPoint point) {
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if ((scroll->remainder != 0 || scroll->over != 0) && encloses(frame, scroll->node, node) && !inside(scroll->rect, point)) {
            return false;
        }
    }
    return true;
}

bool jui_frame_content_point(const JuiFrame *frame, uint32_t node, SdkPoint point, SdkPoint *inner) {
    JuiShift shift = jui_frame_content_shift(frame, node);
    *inner = sdk_point(moved_by(sdk_left(point), shift.across), moved_by(sdk_top(point), shift.down));
    return seen_through(frame, node, point);
}
