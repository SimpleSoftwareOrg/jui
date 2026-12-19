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

static bool one_line_editor(const JuiFrame *frame) {
    return pass_node(frame, frame->editor_node) && (frame->editor_style & sdk_text_one_line) != 0;
}

static bool lines_hold(const JuiFrame *frame) {
    uint32_t node = frame->editor_node;
    JuiBytes letter = {tall_letter, sizeof tall_letter};
    uint32_t line = sdk_height(jui_host_text_size(letter, frame->editor_style & (sdk_text_masked - 1), 0));
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        JuiRect rect = {draw->point, draw->size};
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
    return editing && !same_rect(state.caret, shown) ? detail_ime_rect : 0;
}

static uint32_t caret_detail(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->editor_node;
    JuiRect caret = frame->caret_rect;
    JuiRect clip;
    if (!pass_holds(pass_node_rect(frame, node), caret)) {
        return detail_outside_field;
    }
    if (pass_clip(frame, node, &clip) && pass_meets(clip, pass_node_rect(frame, node)) && !pass_holds(clip, caret)) {
        return detail_outside_clip;
    }
    JuiRect shown = pass_shown(frame, node, caret);
    bool visible = pass_meets(pass_viewport(engine), pass_shown(frame, node, pass_node_rect(frame, node)));
    if (visible && !pass_holds(pass_viewport(engine), shown)) {
        return detail_outside_viewport;
    }
    return ime_detail(engine, shown);
}

void rule_editor(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    if (!one_line_editor(frame)) {
        return;
    }
    if (!lines_hold(frame)) {
        pass_found(pass, invariant_one_line, frame->editor_node, detail_wrapped);
    }
    uint32_t detail = sdk_width(frame->caret_rect.size) > 0 ? caret_detail(pass->engine) : 0;
    if (detail != 0) {
        pass_found(pass, invariant_one_line, frame->editor_node, detail);
    }
}
