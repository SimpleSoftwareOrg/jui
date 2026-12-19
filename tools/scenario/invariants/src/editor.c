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

static bool one_line_box(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if (entry->node == node && entry->role == sdk_role_textbox) {
            return (entry->flags & sdk_a11y_multiline) == 0;
        }
    }
    return false;
}

static bool lines_hold(const JuiFrame *frame, uint32_t node) {
    JuiBytes letter = {tall_letter, sizeof tall_letter};
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        JuiRect rect = {draw->point, draw->size};
        uint32_t line = sdk_height(jui_host_text_size(letter, draw->style & (sdk_text_masked - 1), 0));
        bool text = draw->kind == jui_draw_text && draw->node == node;
        if (text && (sdk_height(draw->size) > line || !pass_holds(pass_node_rect(frame, node), rect))) {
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
    bool scrolled_out = sdk_width(shown.size) == 0;
    return editing && !scrolled_out && !same_rect(state.caret, shown) ? detail_ime_rect : 0;
}

static uint32_t caret_detail(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->editor_node;
    JuiRect caret = frame->caret_rect;
    JuiRect clip;
    if (!pass_holds(pass_node_rect(frame, node), caret)) {
        return detail_outside_field;
    }
    if (pass_clip(frame, node, &clip) && pass_meets(clip, pass_node_rect(frame, node)) && !pass_holds(clip, pass_shown(frame, node, caret))) {
        return detail_outside_clip;
    }
    JuiRect shown = pass_shown(frame, node, caret);
    bool visible = pass_meets(pass_viewport(engine), pass_shown(frame, node, pass_node_rect(frame, node)));
    if (visible && !pass_holds(pass_viewport(engine), shown)) {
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
    if (!pass_node(frame, frame->editor_node) || !one_line_box(frame, frame->editor_node)) {
        return;
    }
    uint32_t detail = sdk_width(frame->caret_rect.size) > 0 ? caret_detail(pass->engine) : 0;
    if (detail != 0) {
        pass_found(pass, invariant_one_line, frame->editor_node, detail);
    }
}
