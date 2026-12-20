#include <string.h>

#include "ctest/ctest.h"
#include "core/regex/regex.h"

typedef struct {
    const char *pattern;
    const char *value;
    JuiRegexVerdict verdict;
} RegexCase;

static char pattern_buffer[1200];
static char value_buffer[20000];

static const RegexCase conformance_cases[] = {
    {"^[0-9]+$", "12345", jui_regex_found},
    {"^[0-9]+$", "abc", jui_regex_missing},
    {"[invalid(", "abc", jui_regex_unsupported},
    {"^abc$", "abc\n", jui_regex_missing},
    {"^\\d+$", "\xd9\xa1\xd9\xa2\xd9\xa3", jui_regex_missing},
    {"^\\w+$", "caf\xc3\xa9", jui_regex_missing},
    {"^a.b$", "a\nb", jui_regex_missing},
    {"^abc$", "ABC", jui_regex_missing},
    {"\\b", "\xc3\xa9", jui_regex_missing},
    {"abc", "xxabcxx", jui_regex_found},
    {"^.$", "\xf0\x9f\x98\x80", jui_regex_found},
    {"^\\u{1F600}+$", "\xf0\x9f\x98\x80\xf0\x9f\x98\x80", jui_regex_found},
    {"(a)\\1", "aa", jui_regex_unsupported},
    {"(?<=a)b", "ab", jui_regex_unsupported},
    {"(?<n>a)", "a", jui_regex_unsupported},
    {"(?i)a", "a", jui_regex_unsupported},
    {"\\p{L}", "a", jui_regex_unsupported},
    {"(a+)+$", "aaa", jui_regex_nested},
    {"(a*){2,5}", "aaa", jui_regex_nested},
    {"(a|ab)*c", "abc", jui_regex_overlapping},
    {"(\\d|[0-5])+", "123", jui_regex_overlapping},
    {"\\d+\\d+", "12", jui_regex_adjacent},
    {"\\d+\\s*\\d+", "12", jui_regex_adjacent},
    {"(?:ab+)?c", "abbc", jui_regex_found},
    {"(a|b)*c", "abac", jui_regex_found},
    {"\\w+\\s+\\w+", "hello world", jui_regex_found},
    {"^[a-z]+@[a-z]+\\.com$", "ada@example.com", jui_regex_found},
    {"^(?=.*\\d).{8,}$", "secret42", jui_regex_found},
};

static const RegexCase nested_cases[] = {
    {"(?:a+){2}", "aa", jui_regex_nested},
    {"(?:(?:a*)b)+", "ab", jui_regex_nested},
    {"(?:(?=a+)b)*", "b", jui_regex_nested},
    {"(?:a{2}){3}", "aaaaaa", jui_regex_found},
    {"(?:a*)?b", "aab", jui_regex_found},
    {"(?:a+){1}", "a", jui_regex_found},
    {"(?:a+){0,1}", "a", jui_regex_found},
    {"(?:x(?:a{1,3})*)+", "xa", jui_regex_nested},
};

static const RegexCase overlapping_cases[] = {
    {"(?:a|b|a)+", "ab", jui_regex_overlapping},
    {"(?:(?:a|ab))*c", "c", jui_regex_overlapping},
    {"(?:a?b|a)*", "ab", jui_regex_overlapping},
    {"(?:a|ab)?c", "abc", jui_regex_found},
    {"(?:a|ab){2}", "aab", jui_regex_found},
    {"(?:x|(?:a|b))*y", "axy", jui_regex_found},
    {"(?:[a-c]|[c-e])*", "c", jui_regex_overlapping},
    {"(?:[a-c]|[d-f])*", "c", jui_regex_found},
    {"(?:.|\\n)*", "x", jui_regex_found},
    {"(?:\\w|\xc3\xa9)*$", "\xc3\xa9", jui_regex_found},
    {"(?:\\W|\xc3\xa9)*$", "\xc3\xa9", jui_regex_overlapping},
    {"(?:(?=a)b|a)*", "a", jui_regex_found},
};

static const RegexCase adjacent_cases[] = {
    {"a*(?:b?)a*", "a", jui_regex_adjacent},
    {"(?:a+)a+", "aa", jui_regex_adjacent},
    {"a+(?=a)a+", "aa", jui_regex_adjacent},
    {"[a-z]+[0-9a]+", "a1", jui_regex_adjacent},
    {"a+b+", "ab", jui_regex_found},
    {".*x.*", "x", jui_regex_found},
    {"a+(?:b){0}a+", "aa", jui_regex_adjacent},
    {"a+(?:b|c?)a+", "aa", jui_regex_adjacent},
    {"\\s+\\S+", "x", jui_regex_missing},
    {"\\D+\\d*\\D+", "x1x", jui_regex_adjacent},
    {"(?:\\d+)?\\d+", "1", jui_regex_found},
};

static const RegexCase order_cases[] = {
    {"(a+)+(", "a", jui_regex_unsupported},
    {"[(a+)+]", "a", jui_regex_found},
    {"(?:a|ab)*\\d+\\d+", "1", jui_regex_overlapping},
};

static const RegexCase lazy_cases[] = {
    {"a+?", "aaa", jui_regex_found},
    {"^a*?$", "aaa", jui_regex_found},
    {"^(?:a|b)*?c$", "ababc", jui_regex_found},
    {"^a{2,3}?$", "aaa", jui_regex_found},
    {"^a??b$", "b", jui_regex_found},
    {"a+?b", "xxaab", jui_regex_found},
    {"^(?:ab)+?$", "abab", jui_regex_found},
};

static const RegexCase lookahead_cases[] = {
    {"^(?!abc)\\w+$", "abd", jui_regex_found},
    {"^(?!abc)\\w+$", "abcd", jui_regex_missing},
    {"(?=$)", "abc", jui_regex_found},
    {"(?!$)", "", jui_regex_missing},
    {"a(?=b)", "ac", jui_regex_missing},
    {"a(?=b)", "ab", jui_regex_found},
    {"(?=(?!b)a)", "ba", jui_regex_found},
    {"(?=(?!b)a)", "bb", jui_regex_missing},
    {"^(?=.*[A-Z])(?=.*\\d)(?!.*\\s).{6,}$", "Passw0rd", jui_regex_found},
    {"^(?=.*[A-Z])(?=.*\\d)(?!.*\\s).{6,}$", "Pass w0rd", jui_regex_missing},
    {"(?=a)+", "a", jui_regex_unsupported},
    {"(?!a)*", "a", jui_regex_unsupported},
    {"x(?=a|b)", "xb", jui_regex_found},
    {"(?=(a))", "a", jui_regex_found},
};

static const RegexCase classes_cases[] = {
    {"[a-c]", "b", jui_regex_found},
    {"^[^a-c]$", "b", jui_regex_missing},
    {"[\\d-]", "-", jui_regex_found},
    {"[\\d-z]", "z", jui_regex_unsupported},
    {"[z-a]", "a", jui_regex_unsupported},
    {"[a--]", "a", jui_regex_unsupported},
    {"[a&&b]", "a", jui_regex_unsupported},
    {"[&]", "&", jui_regex_found},
    {"[[]", "[", jui_regex_unsupported},
    {"[\\]]", "]", jui_regex_found},
    {"[\\b]", "\x08", jui_regex_found},
    {"[\\B]", "B", jui_regex_unsupported},
    {"[^\\s\\S]", "a", jui_regex_missing},
    {"[.]", "x", jui_regex_missing},
    {"[.]", ".", jui_regex_found},
    {"[\\u{1F600}-\\u{1F64F}]", "\xf0\x9f\x98\x83", jui_regex_found},
    {"^\\x41\\u0042\\u{43}$", "ABC", jui_regex_found},
    {"\\u{110000}", "a", jui_regex_unsupported},
    {"\\uD800", "a", jui_regex_unsupported},
    {"[]", "a", jui_regex_unsupported},
    {"[^]", "a", jui_regex_unsupported},
    {"[a-]", "-", jui_regex_found},
    {"[-a]", "-", jui_regex_found},
    {"^.$", "\x0d", jui_regex_missing},
    {"^.$", "\xe2\x80\xa8", jui_regex_missing},
    {"^\\s$", "\xc2\xa0", jui_regex_found},
    {"^\\s$", "\xef\xbb\xbf", jui_regex_found},
    {"^\\S$", "\xc2\xa0", jui_regex_missing},
    {"^\\W$", "\xc3\xa9", jui_regex_found},
    {"\\q", "q", jui_regex_unsupported},
    {"\\-", "-", jui_regex_unsupported},
    {"[\\-]", "-", jui_regex_found},
    {"\\/", "/", jui_regex_found},
    {"a{", "a", jui_regex_unsupported},
    {"a}", "a", jui_regex_unsupported},
    {"a]", "a", jui_regex_unsupported},
    {"\\", "a", jui_regex_unsupported},
    {"\\01", "a", jui_regex_unsupported},
    {"\\x4", "a", jui_regex_unsupported},
    {"\\x4g", "a", jui_regex_unsupported},
    {"[\\x41-\\x43]+$", "ABC", jui_regex_found},
};

static const RegexCase bounds_cases[] = {
    {"a{2}", "a", jui_regex_missing},
    {"^a{2,}$", "aaaaa", jui_regex_found},
    {"^a{2,3}$", "aaaa", jui_regex_missing},
    {"a{65535}", "a", jui_regex_missing},
    {"a{65536}", "a", jui_regex_unsupported},
    {"a{3,2}", "a", jui_regex_unsupported},
    {"a{,3}", "a", jui_regex_unsupported},
    {"a{1", "a", jui_regex_unsupported},
    {"a{x}", "a", jui_regex_unsupported},
    {"x{0}y", "y", jui_regex_found},
    {"^(?:ab){0}$", "", jui_regex_found},
    {"a**", "a", jui_regex_unsupported},
    {"a{2}{3}", "a", jui_regex_unsupported},
    {"a???", "a", jui_regex_unsupported},
    {"^a{0002}$", "aa", jui_regex_found},
    {"^(?:a?){5000}b$", "aab", jui_regex_found},
    {"^(?:\\b|a){3}b$", "aab", jui_regex_found},
    {"^(?:a|(?=b)){3}b$", "ab", jui_regex_found},
    {"^[ab]{3,5}$", "abab", jui_regex_found},
    {"^[ab]{3,5}$", "ababab", jui_regex_missing},
    {"^\\d{3}-\\d{4}$", "555-1234", jui_regex_found},
    {"^.{0,5}$", "abcdef", jui_regex_missing},
    {"^.{0,5}$", "", jui_regex_found},
};

static const RegexCase anchors_cases[] = {
    {"\\bfoo\\b", "a foo b", jui_regex_found},
    {"\\bfoo\\b", "afoo", jui_regex_missing},
    {"\\Bfoo", "afoo", jui_regex_found},
    {"^$", "", jui_regex_found},
    {"$", "abc\n", jui_regex_found},
    {"a$", "a\n", jui_regex_missing},
    {"^", "x", jui_regex_found},
    {"b^", "ab", jui_regex_missing},
    {"a\\b", "a!", jui_regex_found},
    {"a\\B", "ab", jui_regex_found},
    {"(?:^)*a", "ba", jui_regex_found},
    {"^\\b$", "", jui_regex_missing},
    {"^\\B$", "", jui_regex_found},
    {"", "", jui_regex_found},
    {"x*", "yyy", jui_regex_found},
};

static JuiRegexVerdict run_bytes(const char *pattern, size_t pattern_length, const char *value, size_t value_length) {
    JuiBytes pattern_bytes = {(const uint8_t *)pattern, (uint32_t)pattern_length};
    JuiBytes value_bytes = {(const uint8_t *)value, (uint32_t)value_length};
    return jui_regex_test(pattern_bytes, value_bytes);
}

static JuiRegexVerdict run(const char *pattern, const char *value) {
    return run_bytes(pattern, strlen(pattern), value, strlen(value));
}

static void check_cases(ctest_t *test, const RegexCase *cases, size_t count) {
    for (size_t i = 0; i < count; i++) {
        JuiRegexVerdict verdict = run(cases[i].pattern, cases[i].value);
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
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "(", 300), "a"), jui_regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "(a+)+", 52), "a"), jui_regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "(a+)+", 51), "a"), jui_regex_nested);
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
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "a", 256), repeated(value_buffer, "a", 256)), jui_regex_found);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "a", 257), "a"), jui_regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "\xc3\xa9", 256), "\xc3\xa9"), jui_regex_missing);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "\xc3\xa9", 257), "\xc3\xa9"), jui_regex_too_long);
    CHECK_EQ_U64(test, run(repeated(pattern_buffer, "\xf0\x9f\x98\x80", 256), repeated(value_buffer, "\xf0\x9f\x98\x80", 256)), jui_regex_found);
}

static void value_length_limit(ctest_t *test) {
    CHECK_EQ_U64(test, run("^a+$", repeated(value_buffer, "a", 4096)), jui_regex_found);
    CHECK_EQ_U64(test, run("^a+$", repeated(value_buffer, "a", 4097)), jui_regex_missing);
    CHECK_EQ_U64(test, run("a", repeated(value_buffer, "\xc3\xa9", 4096)), jui_regex_missing);
    CHECK_EQ_U64(test, run("\xc3\xa9$", repeated(value_buffer, "\xc3\xa9", 4096)), jui_regex_found);
    CHECK_EQ_U64(test, run("\xc3\xa9", repeated(value_buffer, "\xc3\xa9", 4097)), jui_regex_missing);
    CHECK_EQ_U64(test, run("(a+)+", repeated(value_buffer, "a", 4097)), jui_regex_nested);
}

static void counted_repeats_on_long_values(ctest_t *test) {
    CHECK_EQ_U64(test, run("^\\d{4096}$", repeated(value_buffer, "7", 4096)), jui_regex_found);
    CHECK_EQ_U64(test, run("^\\d{4095}$", repeated(value_buffer, "7", 4096)), jui_regex_missing);
    CHECK_EQ_U64(test, run("^.{0,4096}$", repeated(value_buffer, "x", 4096)), jui_regex_found);
    CHECK_EQ_U64(test, run("^[a-z]{1,65535}$", repeated(value_buffer, "x", 4096)), jui_regex_found);
    CHECK_EQ_U64(test, run("^(?=a{4096})(?=.{4096})(?!b)a+$", repeated(value_buffer, "a", 4096)), jui_regex_found);
    CHECK_EQ_U64(test, run("^(?:a{1,4096}){2}$", repeated(value_buffer, "a", 4096)), jui_regex_found);
    CHECK_EQ_U64(test, run("a{65535}", repeated(value_buffer, "a", 4096)), jui_regex_missing);
    CHECK_EQ_U64(test, run("^(?:ab){100}$", repeated(value_buffer, "ab", 100)), jui_regex_found);
    CHECK_EQ_U64(test, run("^(?:ab){100}$", repeated(value_buffer, "ab", 101)), jui_regex_missing);
    CHECK_EQ_U64(test, run("(?=.*x)(?=.*y)(?!.*z)", repeated(value_buffer, "a", 4096)), jui_regex_missing);
}

static void program_cap_gives_missing(ctest_t *test) {
    CHECK_EQ_U64(test, run("^(?:ab){400}$", repeated(value_buffer, "ab", 400)), jui_regex_found);
    CHECK_EQ_U64(test, run("^(?:ab){600}$", repeated(value_buffer, "ab", 600)), jui_regex_missing);
    CHECK_EQ_U64(test, run("^(?:ab){600}$", repeated(value_buffer, "ab", 10)), jui_regex_missing);
    CHECK_EQ_U64(test, run("^(?:ab){1,600}$", repeated(value_buffer, "ab", 10)), jui_regex_found);
}

static void invalid_utf8(ctest_t *test) {
    CHECK_EQ_U64(test, run("a", "\xff"), jui_regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xc3"), jui_regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xed\xa0\x80"), jui_regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xc0\xaf"), jui_regex_missing);
    CHECK_EQ_U64(test, run("a", "a\xf4\x90\x80\x80"), jui_regex_missing);
    CHECK_EQ_U64(test, run("\xff", "a"), jui_regex_unsupported);
    CHECK_EQ_U64(test, run("a\xc3", "a"), jui_regex_unsupported);
    CHECK_EQ_U64(test, run("\xe0\x80\xaf", "a"), jui_regex_unsupported);
    CHECK_EQ_U64(test, run(".", "\xf4\x8f\xbf\xbf"), jui_regex_found);
}

static void nul_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, run_bytes("^\\0$", 4, "\0", 1), jui_regex_found);
    CHECK_EQ_U64(test, run_bytes("^\\u{0}a$", 8, "\0a", 2), jui_regex_found);
    CHECK_EQ_U64(test, run_bytes("^.$", 3, "\0", 1), jui_regex_found);
    CHECK_EQ_U64(test, run_bytes("a\0", 2, "a", 1), jui_regex_missing);
    CHECK_EQ_U64(test, run_bytes("", 0, "", 0), jui_regex_found);
}

static void repeated_calls_are_independent(ctest_t *test) {
    CHECK_EQ_U64(test, run("^(?=.*\\d)[a-z0-9]{8,}$", "secret42"), jui_regex_found);
    CHECK_EQ_U64(test, run("(a|ab)*c", "abc"), jui_regex_overlapping);
    CHECK_EQ_U64(test, run("^(?=.*\\d)[a-z0-9]{8,}$", "secret4"), jui_regex_missing);
    CHECK_EQ_U64(test, run("^[a-z0-9]{8,}$", "secretab"), jui_regex_found);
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
