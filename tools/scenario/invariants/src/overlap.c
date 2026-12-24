#include "core/host/host.h"
#include "pass.h"

enum {
    overlap_shift = 16,
    overlap_mask = 65535,
    halves = 2,
    look_mask = 255
};

static bool text_of(const JuiDraw *draw, uint32_t node) {
    bool sized = sdk_width(draw->size) > 0 && sdk_height(draw->size) > 0;
    return draw->node == node && pass_words(draw) && sized;
}

static uint32_t shared(uint32_t start, uint32_t length, uint32_t other_start, uint32_t other_length) {
    uint32_t first = start > other_start ? start : other_start;
    uint32_t end = start + length < other_start + other_length ? start + length : other_start + other_length;
    return end > first ? end - first : 0;
}

bool pass_words(const JuiDraw *draw) {
    return draw->kind == jui_draw_text && (draw->text_length > 0 || draw->text_offset == jui_text_unread);
}

uint32_t pass_leading(const JuiDraw *draw) {
    bool caption = (draw->style & sdk_pack_mask) == sdk_style_caption;
    uint32_t line = jui_host_token(caption ? sdk_token_line_height_caption : sdk_token_line_height_body);
    uint32_t font = jui_host_token(caption ? sdk_token_font_size_caption : sdk_token_font_size_body);
    uint32_t half = line > font ? (line - font) / halves : 0;
    return half * halves < sdk_height(draw->size) ? half : 0;
}

static uint32_t overlap_of(const JuiDraw *one, const JuiDraw *two) {
    uint32_t across = shared(sdk_left(one->point), sdk_width(one->size), sdk_left(two->point), sdk_width(two->size));
    uint32_t first = pass_leading(one);
    uint32_t second = pass_leading(two);
    uint32_t top = sdk_top(one->point) + first;
    uint32_t other_top = sdk_top(two->point) + second;
    uint32_t down = shared(top, sdk_height(one->size) - first * halves, other_top, sdk_height(two->size) - second * halves);
    return across > 0 && down > 0 ? (across & overlap_mask) << overlap_shift | (down & overlap_mask) : 0;
}

static bool covers(const JuiDraw *card, const JuiDraw *text) {
    bool opaque = card->node == text->node && card->kind == jui_draw_rect && (card->style & look_mask) == sdk_box_card;
    return opaque && shared(sdk_left(card->point), sdk_width(card->size), sdk_left(text->point), sdk_width(text->size)) > 0 &&
           shared(sdk_top(card->point), sdk_height(card->size), sdk_top(text->point), sdk_height(text->size)) > 0;
}

static bool compared(const JuiFrame *frame, uint32_t node, uint32_t other) {
    bool same_layer = jui_frame_owner(frame, node) == jui_frame_owner(frame, other);
    return node == other || (same_layer && !jui_frame_hidden(frame, other) && pass_encloses(frame, node, other));
}

static JuiRect seen_of(const JuiFrame *frame, const JuiDraw *draw) {
    return pass_seen(frame, draw->node, pass_shown(frame, draw->node, (JuiRect){draw->point, draw->size}));
}

static bool both_shown(const JuiFrame *frame, const JuiDraw *one, const JuiDraw *two) {
    SdkSize both = pass_common(seen_of(frame, one), seen_of(frame, two)).size;
    return one->node == two->node || (sdk_width(both) > 0 && sdk_height(both) > 0);
}

static void check_text(const Pass *pass, uint32_t index) {
    const JuiFrame *frame = pass->frame;
    const JuiDraw *text = &frame->draws[index];
    for (uint32_t i = index + 1; i < frame->draw_count && !covers(&frame->draws[i], text); i++) {
        const JuiDraw *other = &frame->draws[i];
        uint32_t overlap = text_of(other, other->node) ? overlap_of(text, other) : 0;
        if (overlap != 0 && compared(frame, text->node, other->node) && both_shown(frame, text, other)) {
            pass_found(pass, "text_overlap", text->node, overlap);
            return;
        }
    }
}

void rule_overlap(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (pass_node(frame, draw->node) && text_of(draw, draw->node) && !jui_frame_hidden(frame, draw->node)) {
            check_text(pass, i);
        }
    }
}
