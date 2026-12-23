#include "core/host/fonts.h"
#include "core/host/host.h"
#include "fallback.h"

enum {
    line_capacity = 64,
    pixel_limit = 65535,
    continuation_mask = 0xc0,
    continuation_mark = 0x80,
    space_byte = 0x20,
    halves = 2
};

typedef struct {
    uint32_t size;
    uint32_t line;
} Words;

static const Words words[sdk_style_count] = {
    [sdk_style_body] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_caption] = {sdk_token_font_size_caption, sdk_token_line_height_caption},
    [sdk_style_strong] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_inverse] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_placeholder] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_link] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_error] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_borderless] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_code] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_added] = {sdk_token_font_size_body, sdk_token_line_height_body},
    [sdk_style_removed] = {sdk_token_font_size_body, sdk_token_line_height_body},
};

static struct text_line line_storage[line_capacity];
static const struct render_colour no_colour = {0, 0, 0, 0};

static int32_t subpixels(uint32_t pixels_wide) {
    uint32_t bounded = pixels_wide < pixel_limit ? pixels_wide : pixel_limit;
    return (int32_t)(bounded * render_subpixels);
}

static const Words *words_of(uint32_t style) {
    return &words[style < sdk_style_count ? style : sdk_style_body];
}

static struct text_style style_of(uint32_t style) {
    struct paint_fonts fonts = jui_fonts_current();
    struct text_style result = {paint_font_of(&fonts, style), subpixels(jui_host_token(words_of(style)->size)), no_colour};
    return result;
}

static uint32_t pixels(int32_t subpixels) {
    return subpixels > 0 ? ((uint32_t)subpixels + render_subpixels - 1) / render_subpixels : 0;
}

static struct text_span span_of(JuiBytes text) {
    struct text_span span = {text.bytes, text.length};
    return span;
}

static int32_t widest_line(const struct text_style *style, struct text_span span, const struct text_lines *lines) {
    int32_t widest = 0;
    for (uint32_t i = 0; i < lines->count; i++) {
        uint32_t end = lines->items[i].end;
        while (end > lines->items[i].start && span.bytes[end - 1] == space_byte) {
            end--;
        }
        struct text_span part = {span.bytes + lines->items[i].start, end - lines->items[i].start};
        int32_t width = text_width(style, part);
        widest = width > widest ? width : widest;
    }
    return widest;
}

SdkSize jui_host_text_size(JuiBytes text, uint32_t style, uint32_t max_width) {
    struct text_style chosen = style_of(style);
    uint32_t line = jui_host_token(words_of(style)->line);
    if (chosen.font == NULL) {
        return fallback_text_size(text, style, max_width);
    }
    if (text.length == 0) {
        return sdk_size(0, line);
    }
    struct text_span span = span_of(text);
    struct text_lines lines = {line_storage, line_capacity, 0};
    bool wrapped = max_width > 0 && text_wrap(&chosen, span, subpixels(max_width), &lines) && lines.count > 0;
    if (!wrapped) {
        return sdk_size(pixels(text_width(&chosen, span)), line);
    }
    return sdk_size(pixels(widest_line(&chosen, span, &lines)), line * lines.count);
}

static uint32_t byte_of(JuiBytes text, uint32_t index) {
    uint32_t points = 0;
    for (uint32_t byte = 0; byte < text.length; byte++) {
        bool starts = (text.bytes[byte] & continuation_mask) != continuation_mark;
        if (starts && points == index) {
            return byte;
        }
        points += starts ? 1 : 0;
    }
    return text.length;
}

static uint32_t points_before(JuiBytes text, uint32_t end) {
    uint32_t points = 0;
    for (uint32_t byte = 0; byte < end && byte < text.length; byte++) {
        points += (text.bytes[byte] & continuation_mask) != continuation_mark ? 1 : 0;
    }
    return points;
}

uint32_t jui_host_text_offset(JuiBytes text, uint32_t style, uint32_t index) {
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL) {
        return fallback_text_offset(text, style, index);
    }
    if (text.length == 0) {
        return 0;
    }
    int32_t caret = text_caret(&chosen, span_of(text), byte_of(text, index));
    return caret > 0 ? ((uint32_t)caret + render_subpixels / halves) / render_subpixels : 0;
}

uint32_t jui_host_text_index(JuiBytes text, uint32_t style, uint32_t offset) {
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL) {
        return fallback_text_index(text, style, offset);
    }
    if (text.length == 0) {
        return 0;
    }
    uint32_t byte = text_hit(&chosen, span_of(text), subpixels(offset));
    return points_before(text, byte);
}

static bool wrap_block(const struct text_style *chosen, JuiBytes text, uint32_t max_width, struct text_lines *lines) {
    return text_wrap(chosen, span_of(text), subpixels(max_width > 0 ? max_width : pixel_limit), lines) && lines->count > 0;
}

static uint32_t rounded(int32_t amount) {
    return amount > 0 ? ((uint32_t)amount + render_subpixels / halves) / render_subpixels : 0;
}

static uint32_t line_holding(const struct text_lines *lines, uint32_t byte) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < lines->count; i++) {
        found = lines->items[i].start <= byte ? i : found;
    }
    return found;
}

static struct text_span line_span(JuiBytes text, const struct text_line *line) {
    struct text_span span = {text.bytes + line->start, line->end - line->start};
    return span;
}

uint32_t jui_host_text_point(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t index) {
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL) {
        return fallback_text_point(text, style, max_width, index);
    }
    struct text_lines lines = {line_storage, line_capacity, 0};
    if (text.length == 0 || !wrap_block(&chosen, text, max_width, &lines)) {
        return sdk_point(0, 0);
    }
    uint32_t byte = byte_of(text, index);
    uint32_t line = line_holding(&lines, byte);
    int32_t caret = text_caret(&chosen, line_span(text, &lines.items[line]), byte - lines.items[line].start);
    return sdk_point(rounded(caret), line * jui_host_token(words_of(style)->line));
}

uint32_t jui_host_text_hit(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t point) {
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL) {
        return fallback_text_hit(text, style, max_width, point);
    }
    struct text_lines lines = {line_storage, line_capacity, 0};
    if (text.length == 0 || !wrap_block(&chosen, text, max_width, &lines)) {
        return 0;
    }
    uint32_t line = sdk_top(point) / jui_host_token(words_of(style)->line);
    line = line < lines.count ? line : lines.count - 1;
    struct text_span span = line_span(text, &lines.items[line]);
    uint32_t byte = text_hit(&chosen, span, subpixels(sdk_left(point)));
    bool wrapped = line + 1 < lines.count && span.length > 0 && byte >= span.length;
    return points_before(text, lines.items[line].start + (wrapped ? span.length - 1 : byte));
}
