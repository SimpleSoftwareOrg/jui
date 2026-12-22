#include "pass.h"

enum {
    look_mask = 255,
    halves = 2
};

static bool card(const JuiDraw *draw) {
    return draw->kind == jui_draw_rect && (draw->style & look_mask) == sdk_box_card;
}

static int64_t square(int64_t value) {
    return value * value;
}

static int64_t gap_of(uint32_t start, uint32_t length, uint32_t centre) {
    return (int64_t)(start * halves + length) * sdk_path_unit / halves - centre;
}

static bool past_hole(const JuiDraw *arc, const JuiDraw *text) {
    int64_t hole = square(sdk_height(arc->size));
    int64_t across = gap_of(sdk_left(text->point), sdk_width(text->size), sdk_left(arc->point));
    int64_t down = gap_of(sdk_top(text->point), sdk_height(text->size), sdk_top(arc->point));
    int64_t wide = (across < 0 ? -across : across) + (int64_t)sdk_width(text->size) * sdk_path_unit / halves;
    int64_t drawn = sdk_height(text->size) - pass_leading(text) * halves;
    int64_t tall = (down < 0 ? -down : down) + drawn * sdk_path_unit / halves;
    int64_t slack = sdk_path_unit;
    return square(across) + square(down) < hole && square(wide - slack) + square(tall - slack) > hole;
}

static void check_hole(const Pass *pass, uint32_t index) {
    const JuiFrame *frame = pass->frame;
    const JuiDraw *arc = &frame->draws[index];
    for (uint32_t i = index + 1; i < frame->draw_count && frame->draws[i].node == arc->node && !card(&frame->draws[i]); i++) {
        const JuiDraw *text = &frame->draws[i];
        if (text->kind == jui_draw_text && text->text_length > 0 && past_hole(arc, text)) {
            pass_found(pass, "total_in_hole", arc->node, sdk_width(text->size));
            return;
        }
    }
}

void rule_donut(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    uint32_t seen = UINT32_MAX;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        bool ring = draw->kind == jui_draw_arc && sdk_height(draw->size) > 0;
        if (ring && draw->node != seen && pass_node(frame, draw->node)) {
            seen = draw->node;
            check_hole(pass, i);
        }
    }
}
