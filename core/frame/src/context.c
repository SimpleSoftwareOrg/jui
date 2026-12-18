#include "context.h"

#include <string.h>

static JuiEngine *active_engine;

JuiEngine *context_engine(void) {
    return active_engine;
}

void jui_frame_enter(JuiEngine *engine) {
    active_engine = engine;
}

bool context_node(uint32_t node) {
    return active_engine != 0 && node < active_engine->frame.nodes;
}

uint32_t context_min(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

JuiValue context_eval(uint32_t node, uint32_t slot) {
    JuiValue value;
    memset(&value, 0, sizeof value);
    if (!context_node(node)) {
        return value;
    }
    uint32_t item = active_engine->frame.item[node];
    JuiExprInput input = {jui_component_field(&active_engine->tables, active_engine->frame.row[node], slot), &active_engine->data,
                          active_engine->frame.context[node], item == jui_row_none ? 0 : item};
    if (input.program.length == 0 || jui_expr_eval(&active_engine->expr, input, &value) != jui_expr_ok) {
        memset(&value, 0, sizeof value);
    }
    return value;
}

JuiBytes context_text(uint32_t node, uint32_t slot) {
    JuiBytes text = {0, 0};
    JuiValue value = context_eval(node, slot);
    if (jui_expr_text(&active_engine->expr, value, &text) != jui_expr_ok) {
        text.length = 0;
    }
    return text;
}

uint32_t context_keep_text(JuiBytes text) {
    JuiFrame *frame = &active_engine->frame;
    uint32_t offset = frame->text_used;
    if (text.length > jui_frame_text_bytes - offset) {
        frame->refused++;
        return offset;
    }
    if (text.length > 0) {
        memcpy(frame->text + offset, text.bytes, text.length);
    }
    frame->text_used += text.length;
    return offset;
}

void context_draw(uint32_t kind, JuiRect rect, uint32_t style, JuiBytes text) {
    JuiFrame *frame = &active_engine->frame;
    if (frame->draw_count >= jui_draw_cap) {
        frame->refused++;
        return;
    }
    JuiDraw *draw = &frame->draws[frame->draw_count];
    draw->kind = kind;
    draw->point = rect.point;
    draw->size = rect.size;
    draw->style = style;
    draw->text_offset = context_keep_text(text);
    draw->text_length = frame->text_used - draw->text_offset;
    draw->clip = frame->clip[frame->current];
    draw->node = frame->current;
    frame->draw_count++;
}
