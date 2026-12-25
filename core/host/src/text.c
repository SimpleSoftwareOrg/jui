#include "core/host/fonts.h"
#include "core/host/host.h"
#include "fallback.h"
#include "text/edit/edit.h"

#include <string.h>

enum {
    pixel_limit = 65535,
    halves = 2,
    known_text_count = 64,
    known_text_least = 96,
    known_text_first = 32,
    known_text_shift = 32,
    known_size_count = 256
};

typedef struct {
    uint32_t start;
    uint32_t count;
    int32_t widest;
} Lines;

typedef struct {
    const struct text_font *font;
    uint64_t mixed;
    int32_t size;
    uint32_t width;
    uint32_t checked;
    Lines before;
} KnownText;

typedef struct {
    uint32_t font;
    int32_t size;
    uint32_t height;
    uint32_t width;
    uint32_t length;
} Asked;

static KnownText known_texts[known_text_count];
static uint64_t known_marks[known_size_count];
static SdkSize known_sizes[known_size_count];

static const struct render_colour no_colour = {0, 0, 0, 0};

static int32_t subpixels(uint32_t pixels_wide) {
    uint32_t bounded = pixels_wide < pixel_limit ? pixels_wide : pixel_limit;
    return (int32_t)(bounded * render_subpixels);
}

static struct text_style style_of(uint32_t style) {
    struct paint_fonts fonts = jui_fonts_current();
    struct text_style result = {paint_font_of(&fonts, style), subpixels(jui_host_token(paint_words_of(style)->size)), no_colour};
    return result;
}

static uint32_t pixels(int32_t subpixels) {
    return subpixels > 0 ? ((uint32_t)subpixels + render_subpixels - 1) / render_subpixels : 0;
}

static struct text_span span_of(JuiBytes text) {
    struct text_span span = {text.bytes, text.length};
    return span;
}

static struct text_line line_from(const struct text_style *chosen, JuiBytes text, uint32_t start, uint32_t max_width) {
    return text_next_line(chosen, span_of(text), start, subpixels(max_width > 0 ? max_width : pixel_limit));
}

void text_forget(void) {
    for (uint32_t i = 0; i < known_text_count; i++) {
        known_texts[i].checked = 0;
    }
    memset(known_marks, 0, sizeof known_marks);
}

static KnownText *known_text(const struct text_style *chosen, JuiBytes text, uint32_t width) {
    uint64_t first = jui_bytes_mix(width, (JuiBytes){text.bytes, known_text_first});
    KnownText *known = &known_texts[(first >> known_text_shift) % known_text_count];
    bool same = known->font == chosen->font && known->size == chosen->size && known->width == width;
    bool begins = same && known->checked <= text.length && jui_bytes_mix(0, (JuiBytes){text.bytes, known->checked}) == known->mixed;
    if (!begins) {
        *known = (KnownText){.font = chosen->font, .size = chosen->size, .width = width};
    }
    return known;
}

static Lines lines_of(const struct text_style *chosen, JuiBytes text, uint32_t width, KnownText *known) {
    Lines lines = known->before;
    Lines last = lines;
    Lines before = lines;
    while (lines.start < text.length) {
        struct text_line line = line_from(chosen, text, lines.start, width);
        before = last;
        last = lines;
        lines = (Lines){line.end, last.count + 1, line.width > last.widest ? line.width : last.widest};
    }
    if (last.start > known->checked) {
        JuiBytes rest = {text.bytes + known->checked, last.start - known->checked};
        known->mixed = jui_bytes_mix(known->mixed, rest);
        known->checked = last.start;
        known->before = before;
    }
    return lines;
}

static SdkSize size_of(const struct text_style *chosen, JuiBytes text, uint32_t height, uint32_t max_width) {
    if (max_width == 0) {
        return sdk_size(pixels(text_width(chosen, span_of(text))), height);
    }
    KnownText unknown = {.checked = 0};
    KnownText *known = text.length < known_text_least ? &unknown : known_text(chosen, text, max_width);
    Lines lines = lines_of(chosen, text, max_width, known);
    return sdk_size(pixels(lines.widest), height * lines.count < pixel_limit ? height * lines.count : pixel_limit);
}

static uint64_t mark_of(const Asked *asked, JuiBytes text) {
    uint8_t bytes[sizeof *asked];
    memcpy(bytes, asked, sizeof *asked);
    return jui_bytes_mix(jui_bytes_mix(0, (JuiBytes){bytes, sizeof bytes}), text) | 1;
}

SdkSize jui_host_text_size_raw(const uint8_t *bytes, uint32_t length, uint32_t style, uint32_t max_width) {
    JuiBytes text = {bytes, length};
    struct text_style chosen = style_of(style);
    uint32_t height = jui_host_token(paint_words_of(style)->line);
    if (chosen.font == NULL) {
        return fallback_text_size(text, style, max_width);
    }
    if (length == 0) {
        return sdk_size(0, height);
    }
    const Asked asked = {fonts_number(chosen.font), chosen.size, height, max_width, length};
    uint64_t mark = mark_of(&asked, text);
    uint64_t place = (mark >> known_text_shift) % known_size_count;
    if (known_marks[place] != mark) {
        known_sizes[place] = size_of(&chosen, text, height, max_width);
        known_marks[place] = mark;
    }
    return known_sizes[place];
}

uint32_t jui_host_text_offset_raw(const uint8_t *bytes, uint32_t length, uint32_t style, uint32_t index) {
    JuiBytes text = {bytes, length};
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL) {
        return fallback_text_offset(text, style, index);
    }
    if (length == 0) {
        return 0;
    }
    int32_t caret = text_caret(&chosen, span_of(text), jui_bytes_point_at(text, index));
    return caret > 0 ? ((uint32_t)caret + render_subpixels / halves) / render_subpixels : 0;
}

uint32_t jui_host_text_index_raw(const uint8_t *bytes, uint32_t length, uint32_t style, uint32_t offset) {
    JuiBytes text = {bytes, length};
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL) {
        return fallback_text_index(text, style, offset);
    }
    if (length == 0) {
        return 0;
    }
    uint32_t byte = text_hit(&chosen, span_of(text), subpixels(offset));
    return jui_bytes_points_before(text, byte);
}

static uint32_t rounded(int32_t amount) {
    return amount > 0 ? ((uint32_t)amount + render_subpixels / halves) / render_subpixels : 0;
}

static struct text_span line_span(JuiBytes text, const struct text_line *line) {
    struct text_span span = {text.bytes + line->start, line->end - line->start};
    return span;
}

static bool breaks_at(JuiBytes text, uint32_t end) {
    return end > 0 && text.bytes[end - 1] == '\n';
}

uint32_t jui_host_text_point(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t index) {
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL || text.length == 0) {
        return fallback_text_point(text, style, max_width, index);
    }
    uint32_t byte = jui_bytes_point_at(text, index);
    uint32_t top = 0;
    struct text_line line = line_from(&chosen, text, 0, max_width);
    while (line.end <= byte && line.end < text.length) {
        line = line_from(&chosen, text, line.end, max_width);
        top += jui_host_token(paint_words_of(style)->line);
    }
    if (byte == text.length && breaks_at(text, byte)) {
        return sdk_point(0, top + jui_host_token(paint_words_of(style)->line));
    }
    return sdk_point(rounded(text_caret(&chosen, line_span(text, &line), byte - line.start)), top);
}

uint32_t jui_host_text_hit(JuiBytes text, uint32_t style, uint32_t max_width, uint32_t point) {
    struct text_style chosen = style_of(style);
    if (chosen.font == NULL || text.length == 0) {
        return fallback_text_hit(text, style, max_width, point);
    }
    struct text_line line = line_from(&chosen, text, 0, max_width);
    uint32_t above = sdk_top(point) / jui_host_token(paint_words_of(style)->line);
    for (; above > 0 && line.end < text.length; above--) {
        line = line_from(&chosen, text, line.end, max_width);
    }
    if (above > 0 && breaks_at(text, text.length)) {
        return jui_bytes_points(text);
    }
    struct text_span span = line_span(text, &line);
    uint32_t byte = text_hit(&chosen, span, subpixels(sdk_left(point)));
    bool wrapped = (line.end < text.length || breaks_at(text, line.end)) && byte >= span.length;
    return jui_bytes_points_before(text, line.start + (wrapped ? text_edit_previous_cluster(span, byte) : byte));
}
