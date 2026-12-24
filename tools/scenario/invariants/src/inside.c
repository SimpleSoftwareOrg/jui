#include "core/host/host.h"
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

static uint32_t outside(JuiRect text, JuiRect card) {
    uint32_t across = past(sdk_left(text.point), sdk_width(text.size), sdk_left(card.point), sdk_width(card.size));
    uint32_t down = past(sdk_top(text.point), sdk_height(text.size), sdk_top(card.point), sdk_height(card.size));
    return across > down ? across : down;
}

JuiRect pass_text_seen(const JuiFrame *frame, const JuiDraw *text) {
    JuiRect seen = {text->point, text->size};
    uint32_t own = frame->inner[text->node];
    if (text->clip == own && own != frame->clip[text->node] && own <= frame->clip_count) {
        const JuiRect *clip = &frame->clips[own - 1];
        uint32_t edge = sdk_left(clip->point) + sdk_width(clip->size);
        uint32_t room = edge > sdk_left(seen.point) ? edge - sdk_left(seen.point) : 0;
        seen.size = sdk_size(sdk_width(seen.size) < room ? sdk_width(seen.size) : room, sdk_height(seen.size));
    }
    return seen;
}

static uint32_t spilled(const JuiEngine *engine, const JuiDraw *text) {
    const JuiFrame *frame = &engine->frame;
    bool caption = (text->style & look_mask) == sdk_style_caption;
    uint32_t line = jui_host_token(caption ? sdk_token_line_height_caption : sdk_token_line_height_body);
    uint32_t top = sdk_top(text->point);
    uint32_t end = sdk_top(frame->point[text->node]) + sdk_height(frame->size[text->node]);
    bool notice = engine->notice_height > 0 && text == &frame->draws[frame->draw_count - 1];
    end = notice ? sdk_height(engine->viewport) + engine->notice_height : end;
    return sdk_height(text->size) > line && top < end ? past(top, sdk_height(text->size), 0, end) : 0;
}

void rule_inside(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        JuiRect card;
        if (!pass_words(draw) || !pass_node(frame, draw->node) || jui_frame_hidden(frame, draw->node)) {
            continue;
        }
        bool carded = card_of(frame, i, &card);
        uint32_t gone = carded ? outside(pass_text_seen(frame, draw), card) : spilled(pass->engine, draw);
        if (gone > 0) {
            pass_found(pass, carded ? "text_inside_card" : "lines_inside", draw->node, gone);
        }
    }
}
