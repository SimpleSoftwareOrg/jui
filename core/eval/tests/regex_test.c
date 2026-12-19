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

static char pattern_buffer[1200];
static char value_buffer[20000];

static const RegexCase conformance_cases[] = {
    {"^[0-9]+$", "12345", regex_found},
    {"^[0-9]+$", "abc", regex_missing},
    {"[invalid(", "abc", regex_unsupported},
    {"^abc$", "abc\n", regex_missing},
    {"^\\d+$", "\xd9\xa1\xd9\xa2\xd9\xa3", regex_missing},
    {"^\\w+$", "caf\xc3\xa9", regex_missing},
    {"^a.b$", "a\nb", regex_missing},
    {"^abc$", "ABC", regex_missing},
    {"\\b", "\xc3\xa9", regex_missing},
    {"abc", "xxabcxx", regex_found},
    {"^.$", "\xf0\x9f\x98\x80", regex_found},
    {"^\\u{1F600}+$", "\xf0\x9f\x98\x80\xf0\x9f\x98\x80", regex_found},
    {"(a)\\1", "aa", regex_unsupported},
    {"(?<=a)b", "ab", regex_unsupported},
    {"(?<n>a)", "a", regex_unsupported},
    {"(?i)a", "a", regex_unsupported},
    {"\\p{L}", "a", regex_unsupported},
    {"(a+)+$", "aaa", regex_nested},
    {"(a*){2,5}", "aaa", regex_nested},
    {"(a|ab)*c", "abc", regex_overlapping},
    {"(\\d|[0-5])+", "123", regex_overlapping},
    {"\\d+\\d+", "12", regex_adjacent},
    {"\\d+\\s*\\d+", "12", regex_adjacent},
    {"(?:ab+)?c", "abbc", regex_found},
    {"(a|b)*c", "abac", regex_found},
    {"\\w+\\s+\\w+", "hello world", regex_found},
    {"^[a-z]+@[a-z]+\\.com$", "ada@example.com", regex_found},
    {"^(?=.*\\d).{8,}$", "secret42", regex_found},
};

static const RegexCase nested_cases[] = {
    {"(?:a+){2}", "aa", regex_nested},
    {"(?:(?:a*)b)+", "ab", regex_nested},
    {"(?:(?=a+)b)*", "b", regex_nested},
    {"(?:a{2}){3}", "aaaaaa", regex_found},
    {"(?:a*)?b", "aab", regex_found},
    {"(?:a+){1}", "a", regex_found},
    {"(?:a+){0,1}", "a", regex_found},
    {"(?:x(?:a{1,3})*)+", "xa", regex_nested},
};

static const RegexCase overlapping_cases[] = {
    {"(?:a|b|a)+", "ab", regex_overlapping},
    {"(?:(?:a|ab))*c", "c", regex_overlapping},
    {"(?:a?b|a)*", "ab", regex_overlapping},
    {"(?:a|ab)?c", "abc", regex_found},
    {"(?:a|ab){2}", "aab", regex_found},
    {"(?:x|(?:a|b))*y", "axy", regex_found},
    {"(?:[a-c]|[c-e])*", "c", regex_overlapping},
    {"(?:[a-c]|[d-f])*", "c", regex_found},
    {"(?:.|\\n)*", "x", regex_found},
    {"(?:\\w|\xc3\xa9)*$", "\xc3\xa9", regex_found},
    {"(?:\\W|\xc3\xa9)*$", "\xc3\xa9", regex_overlapping},
    {"(?:(?=a)b|a)*", "a", regex_found},
};

static const RegexCase adjacent_cases[] = {
    {"a*(?:b?)a*", "a", regex_adjacent},
    {"(?:a+)a+", "aa", regex_adjacent},
    {"a+(?=a)a+", "aa", regex_adjacent},
    {"[a-z]+[0-9a]+", "a1", regex_adjacent},
    {"a+b+", "ab", regex_found},
    {".*x.*", "x", regex_found},
    {"a+(?:b){0}a+", "aa", regex_adjacent},
    {"a+(?:b|c?)a+", "aa", regex_adjacent},
    {"\\s+\\S+", "x", regex_missing},
    {"\\D+\\d*\\D+", "x1x", regex_adjacent},
    {"(?:\\d+)?\\d+", "1", regex_found},
};

static const RegexCase order_cases[] = {
    {"(a+)+(", "a", regex_unsupported},
    {"[(a+)+]", "a", regex_found},
    {"(?:a|ab)*\\d+\\d+", "1", regex_overlapping},
};

static const RegexCase lazy_cases[] = {
    {"a+?", "aaa", regex_found},
    {"^a*?$", "aaa", regex_found},
    {"^(?:a|b)*?c$", "ababc", regex_found},
    {"^a{2,3}?$", "aaa", regex_found},
    {"^a??b$", "b", regex_found},
    {"a+?b", "xxaab", regex_found},
    {"^(?:ab)+?$", "abab", regex_found},
};

static const RegexCase lookahead_cases[] = {
    {"^(?!abc)\\w+$", "abd", regex_found},
    {"^(?!abc)\\w+$", "abcd", regex_missing},
    {"(?=$)", "abc", regex_found},
    {"(?!$)", "", regex_missing},
    {"a(?=b)", "ac", regex_missing},
    {"a(?=b)", "ab", regex_found},
    {"(?=(?!b)a)", "ba", regex_found},
    {"(?=(?!b)a)", "bb", regex_missing},
    {"^(?=.*[A-Z])(?=.*\\d)(?!.*\\s).{6,}$", "Passw0rd", regex_found},
    {"^(?=.*[A-Z])(?=.*\\d)(?!.*\\s).{6,}$", "Pass w0rd", regex_missing},
    {"(?=a)+", "a", regex_unsupported},
    {"(?!a)*", "a", regex_unsupported},
    {"x(?=a|b)", "xb", regex_found},
    {"(?=(a))", "a", regex_found},
};

static const RegexCase classes_cases[] = {
    {"[a-c]", "b", regex_found},
    {"^[^a-c]$", "b", regex_missing},
    {"[\\d-]", "-", regex_found},
    {"[\\d-z]", "z", regex_unsupported},
    {"[z-a]", "a", regex_unsupported},
    {"[a--]", "a", regex_unsupported},
    {"[a&&b]", "a", regex_unsupported},
    {"[&]", "&", regex_found},
    {"[[]", "[", regex_unsupported},
    {"[\\]]", "]", regex_found},
    {"[\\b]", "\x08", regex_found},
    {"[\\B]", "B", regex_unsupported},
    {"[^\\s\\S]", "a", regex_missing},
    {"[.]", "x", regex_missing},
    {"[.]", ".", regex_found},
    {"[\\u{1F600}-\\u{1F64F}]", "\xf0\x9f\x98\x83", regex_found},
    {"^\\x41\\u0042\\u{43}$", "ABC", regex_found},
    {"\\u{110000}", "a", regex_unsupported},
    {"\\uD800", "a", regex_unsupported},
    {"[]", "a", regex_unsupported},
    {"[^]", "a", regex_unsupported},
    {"[a-]", "-", regex_found},
    {"[-a]", "-", regex_found},
    {"^.$", "\x0d", regex_missing},
    {"^.$", "\xe2\x80\xa8", regex_missing},
    {"^\\s$", "\xc2\xa0", regex_found},
    {"^\\s$", "\xef\xbb\xbf", regex_found},
    {"^\\S$", "\xc2\xa0", regex_missing},
    {"^\\W$", "\xc3\xa9", regex_found},
    {"\\q", "q", regex_unsupported},
    {"\\-", "-", regex_unsupported},
    {"[\\-]", "-", regex_found},
    {"\\/", "/", regex_found},
    {"a{", "a", regex_unsupported},
    {"a}", "a", regex_unsupported},
    {"a]", "a", regex_unsupported},
    {"\\", "a", regex_unsupported},
    {"\\01", "a", regex_unsupported},
    {"\\x4", "a", regex_unsupported},
    {"\\x4g", "a", regex_unsupported},
    {"[\\x41-\\x43]+$", "ABC", regex_found},
};

static const RegexCase bounds_cases[] = {
    {"a{2}", "a", regex_missing},
    {"^a{2,}$", "aaaaa", regex_found},
    {"^a{2,3}$", "aaaa", regex_missing},
    {"a{65535}", "a", regex_missing},
    {"a{65536}", "a", regex_unsupported},
    {"a{3,2}", "a", regex_unsupported},
    {"a{,3}", "a", regex_unsupported},
    {"a{1", "a", regex_unsupported},
    {"a{x}", "a", regex_unsupported},
    {"x{0}y", "y", regex_found},
    {"^(?:ab){0}$", "", regex_found},
    {"a**", "a", regex_unsupported},
    {"a{2}{3}", "a", regex_unsupported},
    {"a???", "a", regex_unsupported},
    {"^a{0002}$", "aa", regex_found},
    {"^(?:a?){5000}b$", "aab", regex_found},
    {"^(?:\\b|a){3}b$", "aab", regex_found},
    {"^(?:a|(?=b)){3}b$", "ab", regex_found},
    {"^[ab]{3,5}$", "abab", regex_found},
    {"^[ab]{3,5}$", "ababab", regex_missing},
    {"^\\d{3}-\\d{4}$", "555-1234", regex_found},
    {"^.{0,5}$", "abcdef", regex_missing},
    {"^.{0,5}$", "", regex_found},
};

static const RegexCase anchors_cases[] = {
    {"\\bfoo\\b", "a foo b", regex_found},
    {"\\bfoo\\b", "afoo", regex_missing},
    {"\\Bfoo", "afoo", regex_found},
    {"^$", "", regex_found},
    {"$", "abc\n", regex_found},
    {"a$", "a\n", regex_missing},
    {"^", "x", regex_found},
    {"b^", "ab", regex_missing},
    {"a\\b", "a!", regex_found},
    {"a\\B", "ab", regex_found},
    {"(?:^)*a", "ba", regex_found},
    {"^\\b$", "", regex_missing},
    {"^\\B$", "", regex_found},
    {"", "", regex_found},
    {"x*", "yyy", regex_found},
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

static void check_cases(ctest_t *test, const RegexCase *cases, size_t count) {
    for (size_t i = 0; i < count; i++) {
        RegexVerdict verdict = run(cases[i].pattern, cases[i].value);
        CHECK_EQ_U64(test, verdict, cases[i].verdict);
        if (verdict != cases[i].verdict) {
            CHECK_EQ_STR(test, cases[i].pattern, cases[i].value);
        }
    }
}

static const char *repeated(char *buffer, const char *unit, size_t times) {
    size_t width = strlen(unit);
    for (size_t i = 0; i < times; i++) {
        memcpy(buffer + i * width, unit, width);
    }
    buffer[times * width] = '\0';
    return buffer;
}

static void conformance(ctest_t *test) {
    check_cases(test, conformance_cases, sizeof conformance_cases / sizeof conformance_cases[0]);
}

static void nested_quantifier(ctest_t *test) {
    check_cases(test, nested_cases, sizeof nested_cases / sizeof nested_cases[0]);
}

static void overlapping_alternation(ctest_t *test) {
    check_cases(test, overlapping_cases, sizeof overlapping_cases / sizeof overlapping_cases[0]);
}

static void adjacent_overlap(ctest_t *test) {
    check_cases(test, adjacent_cases, sizeof adjacent_cases / sizeof adjacent_cases[0]);
}

static void verdict_order(ctest_t *test) {
    check_cases(test, order_cases, sizeof order_cases / sizeof order_cases[0]);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "(", 300), "a"), regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "(a+)+", 52), "a"), regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "(a+)+", 51), "a"), regex_nested);
}

static void lazy_matches_like_greedy(ctest_t *test) {
    check_cases(test, lazy_cases, sizeof lazy_cases / sizeof lazy_cases[0]);
}

static void lookaheads(ctest_t *test) {
    check_cases(test, lookahead_cases, sizeof lookahead_cases / sizeof lookahead_cases[0]);
}

static void classes_and_escapes(ctest_t *test) {
    check_cases(test, classes_cases, sizeof classes_cases / sizeof classes_cases[0]);
}

static void bounds(ctest_t *test) {
    check_cases(test, bounds_cases, sizeof bounds_cases / sizeof bounds_cases[0]);
}

static void anchors(ctest_t *test) {
    check_cases(test, anchors_cases, sizeof anchors_cases / sizeof anchors_cases[0]);
}

static void pattern_length_limit(ctest_t *test) {
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "a", 256), repeated(value_buffer, "a", 256)), regex_found);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "a", 257), "a"), regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "\xc3\xa9", 256), "\xc3\xa9"), regex_missing);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "\xc3\xa9", 257), "\xc3\xa9"), regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "\xf0\x9f\x98\x80", 256), repeated(value_buffer, "\xf0\x9f\x98\x80", 256)), regex_found);
}

static void value_length_limit(ctest_t *test) {
    CHECK_EQ_U64(test, run("^a+$", repeated(value_buffer, "a", 4096)), regex_found);
    CHECK_EQ_U64(test, run("^a+$", repeated(value_buffer, "a", 4097)), regex_missing);
    CHECK_EQ_U64(test, run("a", repeated(value_buffer, "\xc3\xa9", 4096)), regex_missing);
    CHECK_EQ_U64(test, run("\xc3\xa9$", repeated(value_buffer, "\xc3\xa9", 4096)), regex_found);
    CHECK_EQ_U64(test, run("\xc3\xa9", repeated(value_buffer, "\xc3\xa9", 4097)), regex_missing);
    CHECK_EQ_U64(test, run("(a+)+", repeated(value_buffer, "a", 4097)), regex_nested);
}

static void counted_repeats_on_long_values(ctest_t *test) {
    CHECK_EQ_U64(test, run("^\\d{4096}$", repeated(value_buffer, "7", 4096)), regex_found);
    CHECK_EQ_U64(test, run("^\\d{4095}$", repeated(value_buffer, "7", 4096)), regex_missing);
    CHECK_EQ_U64(test, run("^.{0,4096}$", repeated(value_buffer, "x", 4096)), regex_found);
    CHECK_EQ_U64(test, run("^[a-z]{1,65535}$", repeated(value_buffer, "x", 4096)), regex_found);
    CHECK_EQ_U64(test, run("^(?=a{4096})(?=.{4096})(?!b)a+$", repeated(value_buffer, "a", 4096)), regex_found);
    CHECK_EQ_U64(test, run("^(?:a{1,4096}){2}$", repeated(value_buffer, "a", 4096)), regex_found);
    CHECK_EQ_U64(test, run("a{65535}", repeated(value_buffer, "a", 4096)), regex_missing);
    CHECK_EQ_U64(test, run("^(?:ab){100}$", repeated(value_buffer, "ab", 100)), regex_found);
    CHECK_EQ_U64(test, run("^(?:ab){100}$", repeated(value_buffer, "ab", 101)), regex_missing);
    CHECK_EQ_U64(test, run("(?=.*x)(?=.*y)(?!.*z)", repeated(value_buffer, "a", 4096)), regex_missing);
}

static void program_cap_gives_missing(ctest_t *test) {
    CHECK_EQ_U64(test, run("^(?:ab){400}$", repeated(value_buffer, "ab", 400)), regex_found);
    CHECK_EQ_U64(test, run("^(?:ab){600}$", repeated(value_buffer, "ab", 600)), regex_missing);
    CHECK_EQ_U64(test, run("^(?:ab){600}$", repeated(value_buffer, "ab", 10)), regex_missing);
    CHECK_EQ_U64(test, run("^(?:ab){1,600}$", repeated(value_buffer, "ab", 10)), regex_found);
}

static void invalid_utf8(ctest_t *test) {
    CHECK_EQ_U64(test, run("a", "\xff"), regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xc3"), regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xed\xa0\x80"), regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xc0\xaf"), regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xf4\x90\x80\x80"), regex_missing);
    CHECK_EQ_U64(test, run("\xff", "a"), regex_unsupported);
    CHECK_EQ_U64(test, run("a\xc3", "a"), regex_unsupported);
    CHECK_EQ_U64(test, run("\xe0\x80\xaf", "a"), regex_unsupported);
    CHECK_EQ_U64(test, run(".", "\xf4\x8f\xbf\xbf"), regex_found);
}

static void nul_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, run_bytes("^\\0$", 4, "\0", 1), regex_found);
    CHECK_EQ_U64(test, run_bytes("^\\u{0}a$", 8, "\0a", 2), regex_found);
    CHECK_EQ_U64(test, run_bytes("^.$", 3, "\0", 1), regex_found);
    CHECK_EQ_U64(test, run_bytes("a\0", 2, "a", 1), regex_missing);
    CHECK_EQ_U64(test, run_bytes("", 0, "", 0), regex_found);
}

static void repeated_calls_are_independent(ctest_t *test) {
    CHECK_EQ_U64(test, run("^(?=.*\\d)[a-z0-9]{8,}$", "secret42"), regex_found);
    CHECK_EQ_U64(test, run("(a|ab)*c", "abc"), regex_overlapping);
    CHECK_EQ_U64(test, run("^(?=.*\\d)[a-z0-9]{8,}$", "secret4"), regex_missing);
    CHECK_EQ_U64(test, run("^[a-z0-9]{8,}$", "secretab"), regex_found);
}

CTEST_SUITE("regex",
            { "conformance", conformance },
            { "nested_quantifier", nested_quantifier },
            { "overlapping_alternation", overlapping_alternation },
            { "adjacent_overlap", adjacent_overlap },
            { "verdict_order", verdict_order },
            { "lazy_matches_like_greedy", lazy_matches_like_greedy },
            { "lookaheads", lookaheads },
            { "classes_and_escapes", classes_and_escapes },
            { "bounds", bounds },
            { "anchors", anchors },
            { "pattern_length_limit", pattern_length_limit },
            { "value_length_limit", value_length_limit },
            { "counted_repeats_on_long_values", counted_repeats_on_long_values },
            { "program_cap_gives_missing", program_cap_gives_missing },
            { "invalid_utf8", invalid_utf8 },
            { "nul_bytes", nul_bytes },
            { "repeated_calls_are_independent", repeated_calls_are_independent })
