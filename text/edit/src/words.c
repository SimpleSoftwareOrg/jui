#include "internal.h"

static bool word_after(struct text_span span, uint32_t index) {
    uint32_t offset = index;
    return index < span.length && breaks_word_part(text_decode(span, &offset));
}

static bool word_before(struct text_span span, uint32_t index) {
    uint32_t offset = text_edit_previous_cluster(span, index);
    return index > 0 && breaks_word_part(text_decode(span, &offset));
}

uint32_t text_edit_next_word(struct text_span span, uint32_t index) {
    uint32_t cursor = index < span.length ? index : span.length;
    while (cursor < span.length && !word_after(span, cursor)) {
        cursor = text_edit_next_cluster(span, cursor);
    }
    while (cursor < span.length && word_after(span, cursor)) {
        cursor = text_edit_next_cluster(span, cursor);
    }
    return cursor;
}

uint32_t text_edit_previous_word(struct text_span span, uint32_t index) {
    uint32_t cursor = index < span.length ? index : span.length;
    while (cursor > 0 && !word_before(span, cursor)) {
        cursor = text_edit_previous_cluster(span, cursor);
    }
    while (cursor > 0 && word_before(span, cursor)) {
        cursor = text_edit_previous_cluster(span, cursor);
    }
    return cursor;
}

struct text_range text_edit_word_at(struct text_span span, uint32_t index) {
    uint32_t cursor = index < span.length ? index : span.length;
    bool inside = word_after(span, cursor) || word_before(span, cursor);
    if (!inside) {
        struct text_range single = {cursor, text_edit_next_cluster(span, cursor)};
        return single;
    }
    uint32_t start = cursor;
    while (start > 0 && word_before(span, start)) {
        start = text_edit_previous_cluster(span, start);
    }
    uint32_t end = cursor;
    while (end < span.length && word_after(span, end)) {
        end = text_edit_next_cluster(span, end);
    }
    struct text_range word = {start, end};
    return word;
}
