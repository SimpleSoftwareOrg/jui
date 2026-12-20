#include <string.h>

#include "ctest/ctest.h"
#include "core/regex/regex.h"

static JuiBytes text(const char *value) {
    return (JuiBytes){(const uint8_t *)value, (uint32_t)strlen(value)};
}

static void hex_colours_match(ctest_t *test) {
    CHECK_EQ_U64(test, regex_test(text("^#[0-9a-fA-F]{6}$"), text("#1a2b3c")), regex_found);
    CHECK_EQ_U64(test, regex_test(text("^#[0-9a-fA-F]{6}$"), text("not-a-color")), regex_missing);
}

static void unsafe_patterns_are_refused(ctest_t *test) {
    CHECK(test, regex_test(text("(a+)+$"), text("aaaa")) != regex_found);
    CHECK(test, regex_test(text("(?<=a)b"), text("ab")) == regex_unsupported);
}

CTEST_SUITE("pattern",
            {"hex_colours_match", hex_colours_match},
            {"unsafe_patterns_are_refused", unsafe_patterns_are_refused})
