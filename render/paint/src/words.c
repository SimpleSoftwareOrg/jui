#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum { half = 2 };

static struct text_line line_storage[paint_line_capacity];
static uint32_t line_count;
static uint32_t wraps;

const struct text_font *paint_font_of(const struct paint_fonts *fonts, uint32_t style) {
    const struct paint_words *words = &paint_styles[style < sdk_style_count ? style : sdk_style_body];
    if (words->code && fonts->code != NULL) {
        return fonts->code;
    }
    return words->strong ? fonts->strong : fonts->regular;
}

static struct text_style style_of(const struct paint_target *target, uint32_t style, int32_t scale) {
    const struct paint_words *words = &paint_styles[style < sdk_style_count ? style : sdk_style_body];
    struct text_style chosen = {paint_font_of(&target->fonts, style), paint_scaled(jui_host_token(words->size), scale),
                                paint_colour(words->colour)};
    return chosen;
}

static int32_t first_baseline(const struct text_style *style, int32_t top, int32_t line) {
    return top + (line - text_line_height(style)) / half + text_ascent(style);
}

static struct text_lines laid_lines(const struct paint_target *target, const JuiDraw *draw, struct text_span span) {
    struct render_list *list = target->canvas.list;
    if (list->line > 0 && list->next.wrap == wraps) {
        return (struct text_lines){line_storage, paint_line_capacity, line_count};
    }
    struct text_style laid = style_of(target, draw->style, paint_scale_unit);
    struct text_lines lines = {line_storage, paint_line_capacity, 0};
    text_wrap(&laid, span, paint_scaled(sdk_width(draw->size), paint_scale_unit), &lines);
    line_count = lines.count;
    wraps++;
    return lines;
}

static uint32_t draw_lines(struct paint_target *target, const struct text_style *style, struct text_span span, const JuiDraw *draw) {
    JuiRect rect = {draw->point, draw->size};
    struct render_area area = paint_area(&rect, target->scale);
    struct text_lines lines = laid_lines(target, draw, span);
    int32_t line = area.height / (int32_t)(lines.count > 0 ? lines.count : 1);
    struct render_list *list = target->canvas.list;
    uint32_t missing = 0;
    for (uint32_t index = list->line; index < lines.count && !render_list_filled(list); index++) {
        render_list_place(list, list->next.step, index, wraps);
        struct text_span part = {span.bytes + lines.items[index].start, lines.items[index].end - lines.items[index].start};
        struct text_pen pen = {area.left, first_baseline(style, area.top + line * (int32_t)index, line)};
        missing += text_draw(&target->canvas, style, part, pen);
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
