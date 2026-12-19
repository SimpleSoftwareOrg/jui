#include "core/host/fonts.h"
#include "core/host/host.h"
#include "fallback.h"

#include "text/edit/edit.h"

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
    bool strong;
} Words;

static const Words words[sdk_style_count] = {
    [sdk_style_body] = {sdk_token_font_size_body, sdk_token_line_height_body, false},
    [sdk_style_caption] = {sdk_token_font_size_caption, sdk_token_line_height_caption, false},
    [sdk_style_strong] = {sdk_token_font_size_body, sdk_token_line_height_body, true},
    [sdk_style_inverse] = {sdk_token_font_size_body, sdk_token_line_height_body, false},
    [sdk_style_placeholder] = {sdk_token_font_size_body, sdk_token_line_height_body, false},
    [sdk_style_link] = {sdk_token_font_size_body, sdk_token_line_height_body, false},
    [sdk_style_error] = {sdk_token_font_size_body, sdk_token_line_height_body, false},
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
    const Words *chosen = words_of(style);
    struct text_style result = {chosen->strong ? fonts.strong : fonts.regular, subpixels(jui_host_token(chosen->size)), no_colour};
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

static struct text_block block_of(const struct text_style *chosen, JuiBytes text, uint32_t style, struct text_lines *lines) {
    int32_t line = (int32_t)(jui_host_token(words_of(style)->line) * render_subpixels);
    struct text_block block = {chosen, span_of(text), lines, 0, 0, line};
    return block;
}

static bool wrap_block(const struct text_style *chosen, JuiBytes text, uint32_t max_width, struct text_lines *lines) {
    return text_wrap(chosen, span_of(text), subpixels(max_width > 0 ? max_width : pixel_limit), lines) && lines->count > 0;
}

static uint32_t rounded(int32_t amount) {
    return amount > 0 ? ((uint32_t)amount + render_subpixels / halves) / render_subpixels : 0;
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
    struct text_block block = block_of(&chosen, text, style, &lines);
    struct render_area caret = text_edit_caret(&block, byte_of(text, index), 0);
    return sdk_point(rounded(caret.left), rounded(caret.top));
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
    struct text_block block = block_of(&chosen, text, style, &lines);
    return points_before(text, text_edit_hit(&block, subpixels(sdk_left(point)), subpixels(sdk_top(point))));
}
