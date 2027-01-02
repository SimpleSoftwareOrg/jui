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

struct breaks_cluster {
    uint32_t last;
    bool started;
    bool flag;
};

void breaks_line_reset(struct breaks_line *state);
__attribute__((warn_unused_result)) enum breaks_kind breaks_line_next(struct breaks_line *state, uint32_t codepoint);
__attribute__((warn_unused_result)) bool breaks_cluster_boundary(uint32_t before, uint32_t after);
__attribute__((warn_unused_result)) bool breaks_cluster_next(struct breaks_cluster *state, uint32_t codepoint);
__attribute__((warn_unused_result)) bool breaks_pictured(uint32_t codepoint);
__attribute__((warn_unused_result)) bool breaks_word_part(uint32_t codepoint);

#endif
