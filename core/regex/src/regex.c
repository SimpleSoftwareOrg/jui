#include "core/regex/src/internal.h"

static RegexSpace space;

JuiRegexVerdict jui_regex_test(JuiBytes pattern, JuiBytes value) {
    if (jui_bytes_points(pattern) > regex_pattern_cap) {
        return jui_regex_too_long;
    }
    if (!regex_utf8_valid(pattern) || !regex_parse(&space, pattern)) {
        return jui_regex_unsupported;
    }
    JuiRegexVerdict verdict = regex_check(&space);
    if (verdict != jui_regex_found) {
        return verdict;
    }
    uint32_t length = jui_bytes_points(value);
    if (length > regex_value_cap || !regex_utf8_valid(value)) {
        return jui_regex_missing;
    }
    return regex_run(&space, value, length) ? jui_regex_found : jui_regex_missing;
}

static const JuiRegexPart part = {jui_regex_mark, jui_regex_test};

const JuiRegexPart *regex_package(void) {
    return &part;
}
