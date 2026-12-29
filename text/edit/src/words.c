#include "internal.h"

static bool word_after(struct text_span span, uint32_t index) {
    uint32_t offset = index;
    return index < span.length && breaks_word_part(text_decode(span, &offset));
}

static bool word_before(struct text_span span, uint32_t index) {
    uint32_t offset = text_edit_previous_cluster(span, index);
    return index > 0 && breaks_word_part(text_decode(span, &offset));
}

uint32_t text_edit_next_word_raw(const uint8_t *bytes, uint32_t length, uint32_t index) {
    struct text_span span = {bytes, length};
    uint32_t cursor = index < length ? index : length;
    while (cursor < length && !word_after(span, cursor)) {
        cursor = text_edit_next_cluster(span, cursor);
    }
    while (cursor < length && word_after(span, cursor)) {
        cursor = text_edit_next_cluster(span, cursor);
    }
    return cursor;
}

uint32_t text_edit_previous_word_raw(const uint8_t *bytes, uint32_t length, uint32_t index) {
    struct text_span span = {bytes, length};
    uint32_t cursor = index < length ? index : length;
    while (cursor > 0 && !word_before(span, cursor)) {
        cursor = text_edit_previous_cluster(span, cursor);
    }
    while (cursor > 0 && word_before(span, cursor)) {
        cursor = text_edit_previous_cluster(span, cursor);
    }
    return cursor;
}

enum { break_first = '\n', break_count = 4 };

static bool line_break(const uint8_t *bytes, uint32_t length, uint32_t index) {
    uint32_t byte = index < length ? bytes[index] : 0;
    return byte - break_first < break_count;
}

static struct text_range single_cluster(struct text_span span, uint32_t cursor) {
    if (cursor > 0 && line_break(span.bytes, span.length, cursor) && !line_break(span.bytes, span.length, cursor - 1)) {
        struct text_range before = {text_edit_previous_cluster(span, cursor), cursor};
        return before;
    }
    struct text_range single = {cursor, text_edit_next_cluster(span, cursor)};
    return single;
}

struct text_range text_edit_word_at_raw(const uint8_t *bytes, uint32_t length, uint32_t index) {
    struct text_span span = {bytes, length};
    uint32_t cursor = index < length ? index : length;
    bool inside = word_after(span, cursor) || word_before(span, cursor);
    if (!inside) {
        return single_cluster(span, cursor);
    }
    uint32_t start = cursor;
    while (start > 0 && word_before(span, start)) {
        start = text_edit_previous_cluster(span, start);
    }
    uint32_t end = cursor;
    while (end < length && word_after(span, end)) {
        end = text_edit_next_cluster(span, end);
    }
    struct text_range word = {start, end};
    return word;
}
