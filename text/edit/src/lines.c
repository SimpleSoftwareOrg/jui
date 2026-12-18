#include "internal.h"

enum { half = 2 };

uint32_t edit_line_count(const struct text_block *block) {
    return block->lines->count == 0 ? 1 : block->lines->count;
}

struct text_line edit_line(const struct text_block *block, uint32_t line) {
    if (block->lines->count == 0) {
        struct text_line whole = {0, block->span.length, 0};
        return whole;
    }
    return block->lines->items[line < block->lines->count ? line : block->lines->count - 1];
}

static bool drops_last(struct text_span span, struct text_line part, bool spaces) {
    if (part.end <= part.start) {
        return false;
    }
    uint32_t offset = text_edit_previous_cluster(span, part.end);
    uint32_t codepoint = text_decode(span, &offset);
    return codepoint < edit_control_limit || (spaces && codepoint == edit_space);
}

static uint32_t visible_end(const struct text_block *block, uint32_t line) {
    struct text_line part = edit_line(block, line);
    bool wrapped = line + 1 < edit_line_count(block);
    return drops_last(block->span, part, wrapped) ? text_edit_previous_cluster(block->span, part.end) : part.end;
}

struct text_span edit_visible(const struct text_block *block, uint32_t line) {
    struct text_line part = edit_line(block, line);
    struct text_span span = {block->span.bytes + part.start, visible_end(block, line) - part.start};
    return span;
}

uint32_t text_edit_line_of(const struct text_block *block, uint32_t index) {
    uint32_t count = edit_line_count(block);
    for (uint32_t line = 0; line + 1 < count; line++) {
        if (index < edit_line(block, line + 1).start) {
            return line;
        }
    }
    return count - 1;
}

int32_t text_edit_baseline(const struct text_block *block, uint32_t line) {
    int32_t top = block->top + block->line_height * (int32_t)line;
    return top + (block->line_height - text_line_height(block->style)) / half + text_ascent(block->style);
}

struct render_area text_edit_caret(const struct text_block *block, uint32_t index, int32_t width) {
    uint32_t line = text_edit_line_of(block, index);
    struct text_line part = edit_line(block, line);
    struct text_span span = {block->span.bytes + part.start, part.end - part.start};
    uint32_t inside = index > part.start ? index - part.start : 0;
    struct render_area area = {block->left + text_caret(block->style, span, inside), block->top + block->line_height * (int32_t)line, width,
                               block->line_height};
    return area;
}

static uint32_t line_at(const struct text_block *block, int32_t down) {
    int32_t height = block->line_height > 0 ? block->line_height : 1;
    int32_t line = (down - block->top) / height;
    int32_t last = (int32_t)edit_line_count(block) - 1;
    return (uint32_t)(down < block->top ? 0 : (line > last ? last : line));
}

static uint32_t hit_line(const struct text_block *block, uint32_t line, int32_t across) {
    struct text_span visible = edit_visible(block, line);
    return edit_line(block, line).start + text_hit(block->style, visible, across - block->left);
}

uint32_t text_edit_hit(const struct text_block *block, int32_t across, int32_t down) {
    return hit_line(block, line_at(block, down), across);
}

uint32_t text_edit_line_start(const struct text_block *block, uint32_t index) {
    return edit_line(block, text_edit_line_of(block, index)).start;
}

uint32_t text_edit_line_end(const struct text_block *block, uint32_t index) {
    return visible_end(block, text_edit_line_of(block, index));
}

uint32_t text_edit_vertical(const struct text_block *block, uint32_t index, int32_t across, int32_t step) {
    int32_t target = (int32_t)text_edit_line_of(block, index) + step;
    if (target < 0) {
        return 0;
    }
    if (target >= (int32_t)edit_line_count(block)) {
        return block->span.length;
    }
    return hit_line(block, (uint32_t)target, across);
}
