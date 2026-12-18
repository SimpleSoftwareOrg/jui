#ifndef JUI_TEXT_BREAKS_H
#define JUI_TEXT_BREAKS_H

#include <stdbool.h>
#include <stdint.h>

enum breaks_kind { breaks_none = 0, breaks_allowed = 1, breaks_mandatory = 2 };

struct breaks_line {
    uint32_t before;
    bool spaces;
    bool joined;
    bool started;
};

void breaks_line_reset(struct breaks_line *state);
enum breaks_kind breaks_line_next(struct breaks_line *state, uint32_t codepoint);
bool breaks_cluster_boundary(uint32_t before, uint32_t after);
bool breaks_word_part(uint32_t codepoint);

#endif
