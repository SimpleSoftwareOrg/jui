#include "pass.h"

enum {
    look_mask = 255
};

static bool card_of(const JuiFrame *frame, uint32_t index, JuiRect *card) {
    uint32_t node = frame->draws[index].node;
    for (uint32_t i = index; i > 0 && frame->draws[i - 1].node == node; i--) {
        const JuiDraw *draw = &frame->draws[i - 1];
        if (draw->kind == jui_draw_rect && (draw->style & look_mask) == sdk_box_card) {
            *card = (JuiRect){draw->point, draw->size};
            return true;
        }
    }
    return false;
}

static uint32_t past(uint32_t start, uint32_t length, uint32_t outer_start, uint32_t outer_length) {
    uint32_t before = start < outer_start ? outer_start - start : 0;
    uint32_t end = start + length;
    uint32_t outer_end = outer_start + outer_length;
    uint32_t after = end > outer_end ? end - outer_end : 0;
    return before > after ? before : after;
}

static uint32_t outside(const JuiDraw *text, JuiRect card) {
    uint32_t across = past(sdk_left(text->point), sdk_width(text->size), sdk_left(card.point), sdk_width(card.size));
    uint32_t down = past(sdk_top(text->point), sdk_height(text->size), sdk_top(card.point), sdk_height(card.size));
    return across > down ? across : down;
}

void rule_inside(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        JuiRect card;
        bool text = draw->kind == jui_draw_text && draw->text_length > 0 && pass_node(frame, draw->node);
        uint32_t gone = text && !jui_frame_hidden(frame, draw->node) && card_of(frame, i, &card) ? outside(draw, card) : 0;
        if (gone > 0) {
            pass_found(pass, invariant_text_inside_card, draw->node, gone);
        }
    }
}
