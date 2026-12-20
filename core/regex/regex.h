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

JuiRegexVerdict jui_regex_test(JuiBytes pattern, JuiBytes value);

#endif
