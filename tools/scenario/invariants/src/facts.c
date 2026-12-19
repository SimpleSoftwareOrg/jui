#include "pass.h"

bool pass_node(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && node < jui_frame_node_cap;
}

JuiRect pass_node_rect(const JuiFrame *frame, uint32_t node) {
    JuiRect rect = {frame->point[node], frame->size[node]};
    return rect;
}

static uint32_t less(uint32_t value, int32_t taken) {
    int64_t moved = (int64_t)value - taken;
    return moved > 0 ? (uint32_t)moved : 0;
}

JuiRect pass_shown(const JuiFrame *frame, uint32_t node, JuiRect rect) {
    JuiShift shift = jui_frame_content_shift(frame, node);
    JuiRect shown = {sdk_point(less(sdk_left(rect.point), shift.across), less(sdk_top(rect.point), shift.down)), rect.size};
    return shown;
}

JuiRect pass_viewport(const JuiEngine *engine) {
    JuiRect rect = {sdk_point(0, 0), engine->viewport};
    return rect;
}

static uint32_t right_of(JuiRect rect) {
    return sdk_left(rect.point) + sdk_width(rect.size);
}

static uint32_t bottom_of(JuiRect rect) {
    return sdk_top(rect.point) + sdk_height(rect.size);
}

bool pass_meets(JuiRect one, JuiRect two) {
    bool across = sdk_left(one.point) < right_of(two) && sdk_left(two.point) < right_of(one);
    return across && sdk_top(one.point) < bottom_of(two) && sdk_top(two.point) < bottom_of(one);
}

bool pass_holds(JuiRect outer, JuiRect inner) {
    bool across = sdk_left(inner.point) >= sdk_left(outer.point) && right_of(inner) <= right_of(outer);
    return across && sdk_top(inner.point) >= sdk_top(outer.point) && bottom_of(inner) <= bottom_of(outer);
}

bool pass_clip(const JuiFrame *frame, uint32_t node, JuiRect *clip) {
    uint32_t index = frame->clip[node] & ~(uint32_t)jui_clip_layer;
    if (index == 0 || index > frame->clip_count) {
        return false;
    }
    *clip = frame->clips[index - 1];
    return true;
}

uint32_t pass_box(const JuiDraw *draw) {
    return draw->style & ((1u << sdk_variant_shift) - 1);
}

uint32_t pass_variant(const JuiDraw *draw) {
    return draw->kind == jui_draw_rect ? draw->style >> sdk_variant_shift : 0;
}

bool pass_target(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].node == node) {
            return true;
        }
    }
    return false;
}

uint32_t pass_focused(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t node = frame->a11y[i].node;
        bool same = pass_node(frame, node) && engine->focus.row == frame->row[node] && engine->focus.item == frame->item[node];
        if (same && pass_target(frame, node)) {
            return node;
        }
    }
    return jui_row_none;
}

void pass_keep(PassKeys *keys, const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < keys->count; i++) {
        uint32_t kept = keys->nodes[i];
        if (frame->row[kept] == frame->row[node] && frame->item[kept] == frame->item[node]) {
            return;
        }
    }
    if (keys->count < pass_keys_cap) {
        keys->nodes[keys->count++] = node;
    }
}
