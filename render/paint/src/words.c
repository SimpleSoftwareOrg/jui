#include "core/host/host.h"
#include "render/paint/src/internal.h"

enum { half = 2 };

static struct text_line line_storage[paint_line_capacity];

static const struct paint_words *words_of(uint32_t style) {
    uint32_t plain = style & (sdk_text_masked - 1);
    return &paint_styles[plain < sdk_style_count ? plain : sdk_style_body];
}

struct render_colour paint_text_colour(uint32_t style) {
    return paint_colour((style & sdk_text_disabled) != 0 ? sdk_token_color_text_disabled : words_of(style)->colour);
}

static struct text_style style_of(const struct paint_target *target, uint32_t style) {
    const struct paint_words *words = words_of(style);
    struct text_style chosen = {words->strong ? target->fonts.strong : target->fonts.regular,
                                paint_scaled(jui_host_token(words->size), target->scale), paint_text_colour(style)};
    return chosen;
}

static int32_t first_baseline(const struct text_style *style, int32_t top, int32_t line) {
    return top + (line - text_line_height(style)) / half + text_ascent(style);
}

static uint32_t draw_lines(struct text_canvas *canvas, const struct text_style *style, struct text_span span, struct render_area area) {
    struct text_lines lines = {line_storage, paint_line_capacity, 0};
    text_wrap(style, span, area.width, &lines);
    int32_t line = area.height / (int32_t)(lines.count > 0 ? lines.count : 1);
    uint32_t missing = 0;
    for (uint32_t index = 0; index < lines.count; index++) {
        struct text_span part = {span.bytes + lines.items[index].start, lines.items[index].end - lines.items[index].start};
        struct text_pen pen = {area.left, first_baseline(style, area.top + line * (int32_t)index, line)};
        missing += text_draw(canvas, style, part, pen);
    }
    return missing;
}

uint32_t paint_text(struct paint_target *target, const JuiFrame *frame, const JuiDraw *draw) {
    if (draw->text_offset > frame->text_used || draw->text_length > frame->text_used - draw->text_offset) {
        return 0;
    }
    struct text_style style = style_of(target, draw->style);
    if (style.font == NULL) {
        return 0;
    }
    JuiRect rect = {draw->point, draw->size};
    struct text_span span = {frame->text + draw->text_offset, draw->text_length};
    return draw_lines(&target->canvas, &style, span, paint_area(&rect, target->scale));
}
