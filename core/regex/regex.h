#ifndef JUI_CORE_REGEX_REGEX_H
#define JUI_CORE_REGEX_REGEX_H

#include "core/bytes/bytes.h"

typedef enum {
    jui_regex_found,
    jui_regex_missing,
    jui_regex_unsupported,
    jui_regex_too_long,
    jui_regex_nested,
    jui_regex_overlapping,
    jui_regex_adjacent
} JuiRegexVerdict;

enum { jui_regex_mark = 0x52454758 };

typedef struct {
    uint32_t mark;
    JuiRegexVerdict (*test)(JuiBytes pattern, JuiBytes value);
} JuiRegexPart;

__attribute__((warn_unused_result)) JuiRegexVerdict jui_regex_test(JuiBytes pattern, JuiBytes value);
__attribute__((warn_unused_result)) const JuiRegexPart *regex_package(void);

#endif
