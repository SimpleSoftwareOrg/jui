#include <string.h>

#include "ctest/ctest.h"
#include "core/eval/eval.h"

typedef enum {
    regex_found,
    regex_missing,
    regex_unsupported,
    regex_too_long,
    regex_nested,
    regex_overlapping,
    regex_adjacent,
    regex_other
} RegexVerdict;

static const char *const reason_words[] = {"", "", "(UNSUPPORTED_SYNTAX)", "(PATTERN_TOO_LONG)", "(NESTED_QUANTIFIER)",
                                           "(OVERLAPPING_ALTERNATION)", "(ADJACENT_OVERLAP)"};

static JuiData data;
static JuiExpr expr;
static RecordsProgramWriter writer;
static uint8_t program[24576];

typedef struct {
    const char *pattern;
    const char *value;
    RegexVerdict verdict;
} RegexCase;

static const RegexCase verdict_cases[] = {
    {"^[0-9]+$", "12345", regex_found},
    {"^[0-9]+$", "abc", regex_missing},
    {"[invalid(", "abc", regex_unsupported},
    {"(a+)+", "a", regex_nested},
    {"(a|ab)*c", "abc", regex_overlapping},
    {"(?:a+)a+", "aa", regex_adjacent},
};

static void op_text(uint32_t code, const char *text, size_t length) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)length);
}

static RegexVerdict verdict_of_reason(void) {
    JuiBytes reason = jui_eval_reason();
    for (uint32_t i = regex_unsupported; i <= regex_adjacent; i++) {
        size_t width = strlen(reason_words[i]);
        for (uint32_t j = 0; j + width <= reason.length; j++) {
            if (memcmp(reason.bytes + j, reason_words[i], width) == 0) {
                return (RegexVerdict)i;
            }
        }
    }
    return regex_other;
}

static RegexVerdict run_bytes(const char *pattern, size_t pattern_length, const char *value, size_t value_length) {
    jui_data_init(&data);
    if (jui_data_open(&data, 0) != jui_data_ok) {
        return regex_other;
    }
    records_program_reset(&writer);
    op_text(records_op_string, "pattern", strlen("pattern"));
    op_text(records_op_string, pattern, pattern_length);
    op_text(records_op_string, "value", strlen("value"));
    op_text(records_op_string, value, value_length);
    records_program_emit(&writer, records_op_object, 2, 0);
    op_text(records_op_call, "regex", strlen("regex"));
    uint32_t length = records_program_finish(&writer, program, sizeof program);
    JuiExprInput input = {{program, length}, &data, jui_data_root(&data, 0), 0};
    JuiValue result;
    JuiExprStatus status = jui_eval(&expr, input, &result);
    if (status == jui_expr_type_error) {
        return verdict_of_reason();
    }
    JuiBytes key = {(const uint8_t *)"valid", 5};
    JuiValue valid = jui_expr_key(&expr, &data, result, key);
    if (length == 0 || status != jui_expr_ok || valid.type != jui_type_bool) {
        return regex_other;
    }
    return valid.flag ? regex_found : regex_missing;
}

static RegexVerdict run(const char *pattern, const char *value) {
    return run_bytes(pattern, strlen(pattern), value, strlen(value));
}

static void each_verdict(ctest_t *test) {
    jui_eval_regex_set(regex_package());
    for (size_t i = 0; i < sizeof verdict_cases / sizeof verdict_cases[0]; i++) {
        CHECK_EQ_U64(test, run(verdict_cases[i].pattern, verdict_cases[i].value), verdict_cases[i].verdict);
    }
}

static void pattern_too_long(ctest_t *test) {
    jui_eval_regex_set(regex_package());
    char pattern[300];
    memset(pattern, 'a', sizeof pattern - 1);
    pattern[sizeof pattern - 1] = '\0';
    CHECK_EQ_U64(test, run(pattern, "a"), regex_too_long);
}

static void without_the_engine_every_value_passes_and_it_is_asked_for_once(ctest_t *test) {
    jui_eval_regex_set(NULL);
    CHECK(test, !jui_eval_regex_here());
    CHECK(test, !jui_eval_regex_missed());
    CHECK_EQ_U64(test, run("^[0-9]+$", "abc"), regex_found);
    CHECK_EQ_U64(test, run("[invalid(", "abc"), regex_found);
    CHECK(test, jui_eval_regex_missed());
    CHECK_EQ_U64(test, run("^[0-9]+$", "abc"), regex_found);
    CHECK(test, !jui_eval_regex_missed());
    jui_eval_regex_set(regex_package());
    CHECK(test, jui_eval_regex_here());
    CHECK_EQ_U64(test, run("^[0-9]+$", "abc"), regex_missing);
}

CTEST_SUITE("regex_call",
            { "without_the_engine_every_value_passes_and_it_is_asked_for_once",
              without_the_engine_every_value_passes_and_it_is_asked_for_once },
            { "each_verdict", each_verdict },
            { "pattern_too_long", pattern_too_long })
