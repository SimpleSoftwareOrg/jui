#include <stddef.h>

#include "internal.h"

enum { ask_never = 0, ask_now = 1, ask_done = 2 };

static const JuiRegexPart *regex;
static uint32_t asking;

static const char *const regex_reasons[] = {
    "", "", "Invalid or unsafe regex pattern (UNSUPPORTED_SYNTAX)", "Invalid or unsafe regex pattern (PATTERN_TOO_LONG)",
    "Invalid or unsafe regex pattern (NESTED_QUANTIFIER)", "Invalid or unsafe regex pattern (OVERLAPPING_ALTERNATION)",
    "Invalid or unsafe regex pattern (ADJACENT_OVERLAP)",
};

void jui_eval_regex_set(const JuiRegexPart *part) {
    regex = part;
}

bool jui_eval_regex_here(void) {
    return regex != NULL;
}

bool jui_eval_regex_missed(void) {
    bool missed = asking == ask_now;
    asking = missed ? ask_done : asking;
    return missed;
}

JuiExprStatus eval_regex_call(const EvalCall *call, JuiValue *result) {
    JuiBytes pattern = {0, 0};
    JuiBytes value = {0, 0};
    JuiValue first;
    JuiValue second;
    eval_argument(call, "pattern", &first);
    eval_argument(call, "value", &second);
    if (!eval_text_raw(call, &first, &pattern) || !eval_text_raw(call, &second, &value)) {
        return jui_expr_full;
    }
    if (regex == NULL) {
        asking = asking == ask_never ? ask_now : asking;
        return eval_validity(call, true, result);
    }
    JuiRegexVerdict verdict = regex->test(pattern, value);
    if (verdict != jui_regex_found && verdict != jui_regex_missing) {
        return eval_fail(regex_reasons[verdict], pattern);
    }
    return eval_validity(call, verdict == jui_regex_found, result);
}
