#include <string.h>

#include "core/host/host.h"
#include "pass.h"

enum {
    detail_wrapped = 1,
    detail_outside_field = 2,
    detail_outside_clip = 3,
    detail_outside_viewport = 4,
    detail_ime_rect = 5
};

static const uint8_t tall_letter[] = {'M'};

typedef struct {
    int64_t left;
    int64_t top;
    int64_t right;
    int64_t bottom;
} Bounds;

static const JuiA11y *text_box(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if (entry->node == node && entry->role == sdk_role_textbox) {
            return entry;
        }
    }
    return 0;
}

static bool one_line_box(const JuiFrame *frame, uint32_t node) {
    const JuiA11y *entry = text_box(frame, node);
    return entry != 0 && (entry->flags & sdk_a11y_multiline) == 0;
}

static bool field_box(const JuiFrame *frame, uint32_t node, JuiRect *box) {
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind == jui_draw_rect && draw->node == node && pass_box(draw) == sdk_box_field) {
            box->point = draw->point;
            box->size = draw->size;
            return true;
        }
    }
    return false;
}

static bool clipped_across(const JuiFrame *frame, const JuiDraw *draw, JuiRect box) {
    uint32_t index = draw->clip & ~(uint32_t)jui_clip_layer;
    if (index == 0 || index > frame->clip_count) {
        return false;
    }
    JuiRect clip = frame->clips[index - 1];
    int64_t left = sdk_left(clip.point);
    int64_t right = left + sdk_width(clip.size);
    return left >= sdk_left(box.point) && right <= (int64_t)sdk_left(box.point) + sdk_width(box.size);
}

static bool held_down(JuiRect outer, JuiRect inner) {
    int64_t top = sdk_top(inner.point);
    int64_t bottom = top + sdk_height(inner.size);
    return top >= sdk_top(outer.point) && bottom <= (int64_t)sdk_top(outer.point) + sdk_height(outer.size);
}

static bool text_holds(const JuiFrame *frame, const JuiDraw *draw, JuiRect box, bool boxed) {
    JuiBytes letter = {tall_letter, sizeof tall_letter};
    JuiRect rect = {draw->point, draw->size};
    uint32_t line = sdk_height(jui_host_text_size(letter, draw->style & (sdk_text_masked - 1), 0));
    if (boxed && !pass_meets(box, rect)) {
        return true;
    }
    bool across = pass_holds(box, rect) || (boxed && held_down(box, rect) && clipped_across(frame, draw, box));
    return sdk_height(draw->size) <= line && across;
}

static bool lines_hold(const JuiFrame *frame, uint32_t node) {
    JuiRect box = pass_node_rect(frame, node);
    bool boxed = field_box(frame, node, &box);
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (draw->kind == jui_draw_text && draw->node == node && !text_holds(frame, draw, box, boxed)) {
            return false;
        }
    }
    return true;
}

static bool same_rect(JuiRect one, JuiRect two) {
    return one.point == two.point && one.size == two.size;
}

static uint32_t ime_detail(JuiEngine *engine, JuiRect shown) {
    JuiEditState state;
    memset(&state, 0, sizeof state);
    bool editing = jui_frame_edit_state(engine, &state);
    bool whole = shown.size == engine->frame.caret_rect.size;
    return editing && whole && !same_rect(state.caret, shown) ? detail_ime_rect : 0;
}

static Bounds bounds_of(JuiRect rect, JuiShift moved) {
    int64_t left = (int64_t)sdk_left(rect.point) - moved.across;
    int64_t top = (int64_t)sdk_top(rect.point) - moved.down;
    Bounds bounds = {left, top, left + sdk_width(rect.size), top + sdk_height(rect.size)};
    return bounds;
}

static bool bounds_hold(Bounds outer, Bounds inner) {
    return inner.left >= outer.left && inner.top >= outer.top && inner.right <= outer.right && inner.bottom <= outer.bottom;
}

static JuiShift plane_shift(const JuiFrame *frame, uint32_t node, JuiRect clip) {
    JuiShift moved = {0, 0};
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        const JuiScroll *scroll = &frame->scrolls[i];
        if (same_rect(scroll->rect, clip) && pass_encloses(frame, scroll->node, node)) {
            JuiShift inner = jui_frame_content_shift(frame, node);
            JuiShift outer = jui_frame_content_shift(frame, scroll->node);
            moved.across = inner.across - outer.across;
            moved.down = inner.down - outer.down;
        }
    }
    return moved;
}

static bool outside_clip(const JuiFrame *frame, uint32_t node, JuiRect caret) {
    JuiRect clip;
    if (!pass_clip(frame, node, &clip)) {
        return false;
    }
    JuiShift moved = plane_shift(frame, node, clip);
    JuiShift still = {0, 0};
    Bounds area = bounds_of(clip, still);
    Bounds field = bounds_of(pass_node_rect(frame, node), moved);
    Bounds mark = bounds_of(caret, moved);
    return bounds_hold(area, field) && !bounds_hold(area, mark);
}

static bool caret_moved(const Pass *pass) {
    const JuiFocus *focus = &pass->engine->focus;
    bool refocused = focus->row != pass->checks->focus_row || focus->item != pass->checks->focus_item;
    return pass->checks->edited || pass->checks->focus_moved || refocused;
}

static uint32_t caret_detail(JuiEngine *engine, bool moved) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->editor_node;
    JuiRect caret = frame->caret_rect;
    if (!pass_holds(pass_node_rect(frame, node), caret)) {
        return detail_outside_field;
    }
    if (outside_clip(frame, node, caret)) {
        return detail_outside_clip;
    }
    JuiRect shown = pass_shown(frame, node, caret);
    bool visible = pass_meets(pass_viewport(engine), pass_shown(frame, node, pass_node_rect(frame, node)));
    if (moved && visible && !pass_holds(pass_viewport(engine), shown)) {
        return detail_outside_viewport;
    }
    return ime_detail(engine, shown);
}

static void boxes_hold(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t node = frame->a11y[i].node;
        bool box = frame->a11y[i].role == sdk_role_textbox && pass_node(frame, node) && !jui_frame_hidden(frame, node);
        if (box && one_line_box(frame, node) && !lines_hold(frame, node)) {
            pass_found(pass, invariant_one_line, node, detail_wrapped);
        }
    }
}

void rule_editor(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    boxes_hold(pass);
    if (!pass_node(frame, frame->editor_node) || text_box(frame, frame->editor_node) == 0) {
        return;
    }
    uint32_t detail = sdk_width(frame->caret_rect.size) > 0 ? caret_detail(pass->engine, caret_moved(pass)) : 0;
    if (detail != 0) {
        pass_found(pass, invariant_one_line, frame->editor_node, detail);
    }
}
