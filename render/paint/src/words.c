#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum { half = 2 };

static const struct paint_words *words_of(uint32_t style) {
    return &paint_styles[style < sdk_style_count ? style : sdk_style_body];
}

const struct text_font *paint_font_of(const struct paint_fonts *fonts, uint32_t style) {
    const struct paint_words *words = words_of(style);
    if (words->code && fonts->code != NULL) {
        return fonts->code;
    }
    return words->strong ? fonts->strong : fonts->regular;
}

static struct text_style style_of(const struct paint_target *target, uint32_t style, int32_t scale) {
    const struct paint_words *words = words_of(style);
    struct text_style chosen = {paint_font_of(&target->fonts, style), paint_scaled(jui_host_token(words->size), scale),
                                paint_colour(words->colour)};
    return chosen;
}

static int32_t first_baseline(const struct text_style *style, int32_t top, int32_t line) {
    return top + (line - text_line_height(style)) / half + text_ascent(style);
}

static int32_t line_height(const struct paint_target *target, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    uint32_t one = jui_host_token(words_of(draw->style)->line);
    uint32_t count = one > 0 ? sdk_height(draw->size) / one : 0;
    return paint_area(&rect, target->scale).height / (int32_t)(count > 0 ? count : 1);
}

static uint32_t draw_lines(struct paint_target *target, const struct text_style *style, struct text_span span, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    struct text_style laid = style_of(target, draw->style, paint_scale_unit);
    int32_t height = line_height(target, draw);
    struct render_list *list = target->canvas.list;
    uint32_t start = list->line > 0 ? list->next.byte : 0;
    uint32_t missing = 0;
    for (uint32_t index = list->line; start < span.length && !render_list_filled(list); index++) {
        render_list_place(list, list->next.step, index, start);
        struct text_line line = text_next_line(&laid, span, start, paint_scaled(sdk_width(draw->size), paint_scale_unit));
        struct text_span part = {span.bytes + start, line.end - start};
        struct text_pen pen = {area.left, first_baseline(style, area.top + height * (int32_t)index, height)};
        missing += text_draw(&target->canvas, style, part, pen);
        start = line.end;
    }
    return missing;
}

uint32_t paint_text(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    if (draw->text_offset > frame->text_used || draw->text_length > frame->text_used - draw->text_offset) {
        return 0;
    }
    struct text_style style = style_of(target, draw->style, target->scale);
    if (style.font == NULL) {
        return 0;
    }
    struct text_span span = {frame->text + draw->text_offset, draw->text_length};
    return draw_lines(target, &style, span, draw);
}
