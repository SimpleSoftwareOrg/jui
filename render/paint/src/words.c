#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum { half = 2 };

__attribute__((noinline)) const struct paint_words *paint_words_of(uint32_t style) {
    uint32_t plain = style & (sdk_text_masked - 1);
    return &paint_styles[plain < sdk_style_count ? plain : sdk_style_body];
}

const struct text_font *paint_font_of(const struct paint_fonts *fonts, uint32_t style) {
    const struct paint_words *words = paint_words_of(style);
    if (words->code && fonts->code != NULL) {
        return fonts->code;
    }
    return words->strong || (style & sdk_text_strong) != 0 ? fonts->strong : fonts->regular;
}

static struct text_style style_of(const struct paint_target *target, uint32_t style, int32_t scale) {
    const struct paint_words *words = paint_words_of(style);
    struct text_style chosen = {paint_font_of(&target->fonts, style), paint_scaled(jui_host_token(words->size), scale),
                                paint_ink(style)};
    return chosen;
}

static int32_t first_baseline(const struct text_style *style, int32_t top, int32_t line) {
    return top + (line - text_line_height(style)) / half + text_ascent(style);
}

static int32_t line_height(const struct paint_target *target, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    uint32_t one = jui_host_token(paint_words_of(draw->style)->line);
    uint32_t count = one > 0 ? sdk_height(draw->size) / one : 0;
    return paint_area(&rect, target->scale).height / (int32_t)(count > 0 ? count : 1);
}

static struct render_area first_line(const struct paint_target *target, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    area.left -= paint_scaled(draw->style >> sdk_text_width_shift, target->scale);
    area.height = line_height(target, draw);
    return area;
}

static uint32_t draw_line(struct paint_target *target, const struct text_style *style, struct text_span span, const struct render_area *line) {
    if (render_list_above(target->canvas.list, line->top + line->height * half)) {
        return 0;
    }
    struct text_pen pen = {line->left, first_baseline(style, line->top, line->height)};
    return text_draw(&target->canvas, style, span, pen);
}

static uint32_t draw_hyphen(struct paint_target *target, const struct text_style *style, struct text_span words, struct render_area line) {
    line.left += text_width(style, words);
    return draw_line(target, style, text_hyphen, &line);
}

static uint32_t draw_lines(struct paint_target *target, const struct text_style *style, struct text_span span, const JuiDraw *draw) {
    struct render_area area = first_line(target, draw);
    struct text_style laid = style_of(target, draw->style, paint_scale_unit);
    struct render_list *list = target->canvas.list;
    area.top += area.height * (int32_t)list->line;
    uint32_t start = list->line > 0 ? list->next.byte : 0;
    uint32_t missing = 0;
    for (uint32_t index = list->line; start < span.length && !render_list_filled(list) && !render_list_below(list, area.top - area.height); index++) {
        render_list_place(list, list->next.step, index, start);
        struct text_line line = text_next_line(&laid, span, start, paint_scaled(sdk_width(draw->size), paint_scale_unit));
        struct text_span words = {span.bytes + start, line.end - start};
        missing += draw_line(target, style, words, &area);
        missing += text_breaks_softly(span, line.end) ? draw_hyphen(target, style, words, area) : 0;
        area.top += area.height;
        start = line.end;
    }
    return missing;
}

uint32_t paint_text(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    struct text_style style = style_of(target, draw->style, target->scale);
    if (style.font == NULL) {
        return 0;
    }
    target->canvas.owner = draw->node;
    JuiBytes words = jui_frame_words(frame, draw);
    struct text_span span = {words.bytes, words.length};
    return draw_lines(target, &style, span, draw);
}
