#include "tools/scenario/invariants/invariants.h"

#include "core/host/host.h"

static const uint8_t tall_letter[] = {'M'};

static uint32_t variant_nodes(const JuiFrame *frame, uint32_t variant) {
    uint32_t first = jui_row_none;
    uint32_t count = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool marked = draw->kind == jui_draw_rect && (draw->style >> sdk_variant_shift & variant) != 0;
        if (marked && draw->node != first) {
            count += first == jui_row_none || count == 1 ? 1 : 0;
            first = first == jui_row_none ? draw->node : first;
        }
    }
    return count;
}

static bool single_choice(const JuiEngine *engine, uint32_t container) {
    uint32_t mark = jui_frame_selection_of(&engine->frame, container);
    return mark != jui_row_none && (engine->frame.selections[mark].flags & sdk_selection_multiple) == 0;
}

static uint32_t selected_in(const JuiEngine *engine, uint32_t container) {
    const JuiFrame *frame = &engine->frame;
    uint32_t count = 0;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        bool selected = (frame->a11y[i].flags & sdk_a11y_selected) != 0;
        count += selected && jui_frame_selection_container(engine, frame->a11y[i].node) == container ? 1 : 0;
    }
    return count;
}

static bool one_selected(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        uint32_t container = jui_frame_selection_container(engine, frame->a11y[i].node);
        if (container != jui_row_none && single_choice(engine, container) && selected_in(engine, container) > 1) {
            return false;
        }
    }
    return true;
}

static bool inside(JuiRect rect, SdkPoint point, SdkSize size) {
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t bottom = sdk_top(point) + sdk_height(size);
    return sdk_left(rect.point) >= sdk_left(point) && sdk_top(rect.point) >= sdk_top(point) &&
           sdk_left(rect.point) + sdk_width(rect.size) <= right && sdk_top(rect.point) + sdk_height(rect.size) <= bottom;
}

static bool one_line_editor(const JuiFrame *frame) {
    return frame->editor_node < frame->nodes && (frame->editor_style & sdk_text_one_line) != 0;
}

static bool lines_hold(const JuiFrame *frame) {
    uint32_t node = frame->editor_node;
    JuiBytes letter = {tall_letter, sizeof tall_letter};
    uint32_t line = sdk_height(jui_host_text_size(letter, frame->editor_style & (sdk_text_masked - 1), 0));
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        JuiRect rect = {draw->point, draw->size};
        bool text = draw->kind == jui_draw_text && draw->node == node;
        if (text && (sdk_height(draw->size) > line || !inside(rect, frame->point[node], frame->size[node]))) {
            return false;
        }
    }
    return true;
}

static bool caret_holds(const JuiFrame *frame) {
    uint32_t node = frame->editor_node;
    return sdk_width(frame->caret_rect.size) == 0 || inside(frame->caret_rect, frame->point[node], frame->size[node]);
}

uint32_t invariants_broken(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t broken = variant_nodes(frame, sdk_variant_pressed) > 1 ? invariant_one_pressed : 0;
    broken |= variant_nodes(frame, sdk_variant_focused) > 1 ? invariant_one_focused : 0;
    broken |= one_selected(engine) ? 0 : invariant_one_selected;
    if (one_line_editor(frame)) {
        broken |= lines_hold(frame) ? 0 : invariant_one_line;
        broken |= caret_holds(frame) ? 0 : invariant_caret_inside;
    }
    return broken;
}

const char *invariants_name(uint32_t broken) {
    if ((broken & invariant_one_pressed) != 0) {
        return "more than one component draws pressed";
    }
    if ((broken & invariant_one_focused) != 0) {
        return "more than one component draws focused";
    }
    if ((broken & invariant_one_selected) != 0) {
        return "a single-selection list shows more than one selected item";
    }
    if ((broken & invariant_one_line) != 0) {
        return "a one-line field's text takes more than one line or leaves the field";
    }
    return broken != 0 ? "the caret of a one-line field leaves the field" : "none";
}
