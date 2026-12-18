#include "internal.h"

enum { underline_divisor = 16, underline_least = 64 };

static void push(struct text_areas *areas, struct render_area area) {
    if (areas->count < areas->capacity && area.width > 0) {
        areas->items[areas->count] = area;
        areas->count++;
    }
}

static struct render_area line_part(const struct text_block *block, uint32_t line, struct text_range range) {
    struct text_line part = edit_line(block, line);
    struct text_span span = {block->span.bytes + part.start, part.end - part.start};
    uint32_t start = range.start > part.start ? range.start : part.start;
    uint32_t end = range.end < part.end ? range.end : part.end;
    int32_t left = text_caret(block->style, span, start - part.start);
    int32_t right = end > start ? text_caret(block->style, span, end - part.start) : left;
    struct render_area area = {block->left + left, block->top + block->line_height * (int32_t)line, right - left, block->line_height};
    return area;
}

static void each_line(const struct text_block *block, struct text_range range, struct text_areas *areas, bool underline) {
    uint32_t count = edit_line_count(block);
    int32_t size = block->style->size / underline_divisor;
    int32_t thickness = size > underline_least ? size : underline_least;
    for (uint32_t line = 0; line < count; line++) {
        struct text_line part = edit_line(block, line);
        if (range.end <= part.start || range.start >= part.end) {
            continue;
        }
        struct render_area area = line_part(block, line, range);
        if (underline) {
            area.top = text_edit_baseline(block, line) + thickness;
            area.height = thickness;
        }
        push(areas, area);
    }
}

void text_edit_selection(const struct text_block *block, struct text_range range, struct text_areas *areas) {
    areas->count = 0;
    each_line(block, range, areas, false);
}

void text_edit_underline(const struct text_block *block, struct text_range range, struct text_areas *areas) {
    areas->count = 0;
    each_line(block, range, areas, true);
}
