#ifndef JUI_TEXT_EDIT_INTERNAL_H
#define JUI_TEXT_EDIT_INTERNAL_H

#include "text/breaks/breaks.h"
#include "text/edit/edit.h"

enum { edit_space = ' ', edit_control_limit = 0x20 };

struct edit_cursor {
    struct text_span span;
    uint32_t offset;
    uint32_t previous;
    uint32_t codepoint;
    bool started;
};

struct text_line edit_line(const struct text_block *block, uint32_t line);
uint32_t edit_line_count(const struct text_block *block);
struct text_span edit_visible(const struct text_block *block, uint32_t line);
void edit_cursor_open(struct edit_cursor *cursor, struct text_span span);
bool edit_cursor_cluster(struct edit_cursor *cursor, uint32_t *start);
bool edit_blank(uint32_t codepoint);

#endif
