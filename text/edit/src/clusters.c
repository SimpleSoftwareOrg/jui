#include "internal.h"

bool edit_blank(uint32_t codepoint) {
    return codepoint == edit_space || codepoint < edit_control_limit;
}

void edit_cursor_open(struct edit_cursor *cursor, struct text_span span) {
    *cursor = (struct edit_cursor){.span = span};
}

bool edit_cursor_cluster(struct edit_cursor *cursor, uint32_t *start) {
    while (cursor->offset < cursor->span.length) {
        uint32_t here = cursor->offset;
        uint32_t codepoint = text_decode(cursor->span, &cursor->offset);
        if (breaks_cluster_next(&cursor->cluster, codepoint)) {
            *start = here;
            return true;
        }
    }
    return false;
}

uint32_t text_edit_next_cluster_raw(const uint8_t *bytes, uint32_t length, uint32_t index) {
    struct text_span span = {bytes, length};
    struct edit_cursor cursor;
    edit_cursor_open(&cursor, span);
    uint32_t start = 0;
    while (edit_cursor_cluster(&cursor, &start)) {
        if (start > index) {
            return start;
        }
    }
    return length;
}

uint32_t text_edit_previous_cluster_raw(const uint8_t *bytes, uint32_t length, uint32_t index) {
    struct text_span span = {bytes, length};
    struct edit_cursor cursor;
    edit_cursor_open(&cursor, span);
    uint32_t start = 0;
    uint32_t found = 0;
    while (edit_cursor_cluster(&cursor, &start) && start < index) {
        found = start;
    }
    return found;
}
