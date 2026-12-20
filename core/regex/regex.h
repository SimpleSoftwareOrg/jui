#ifndef JUI_CORE_REGEX_REGEX_H
#define JUI_CORE_REGEX_REGEX_H

#include "core/data/data.h"

typedef enum {
    regex_found,
    regex_missing,
    regex_unsupported,
    regex_too_long,
    regex_nested,
    regex_overlapping,
    regex_adjacent
} RegexVerdict;

RegexVerdict regex_test(JuiBytes pattern, JuiBytes value);

#endif
