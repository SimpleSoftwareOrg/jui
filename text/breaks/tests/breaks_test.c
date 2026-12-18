#include "ctest/ctest.h"
#include "text/breaks/breaks.h"

enum { longest = 16 };

static void kinds_of(const uint32_t *text, uint32_t count, enum breaks_kind *kinds) {
    struct breaks_line state;
    breaks_line_reset(&state);
    for (uint32_t index = 0; index < count; index++) {
        kinds[index] = breaks_line_next(&state, text[index]);
    }
}

static void words_break_after_spaces(ctest_t *test) {
    const uint32_t text[] = {'a', 'b', ' ', ' ', 'c', '-', 'd', '(', 'e', ')', ' ', '(', 'f'};
    enum breaks_kind kinds[longest];
    kinds_of(text, sizeof text / sizeof text[0], kinds);
    CHECK_EQ_U64(test, kinds[1], breaks_none);
    CHECK_EQ_U64(test, kinds[2], breaks_none);
    CHECK_EQ_U64(test, kinds[4], breaks_allowed);
    CHECK_EQ_U64(test, kinds[5], breaks_none);
    CHECK_EQ_U64(test, kinds[6], breaks_allowed);
    CHECK_EQ_U64(test, kinds[7], breaks_none);
    CHECK_EQ_U64(test, kinds[9], breaks_none);
    CHECK_EQ_U64(test, kinds[11], breaks_allowed);
}

static void numbers_and_quotes_stay_whole(ctest_t *test) {
    const uint32_t text[] = {'1', '.', '5', ' ', 0x20AC, '3', ' ', 'd', 'o', 0x2019, 't', ' ', 0xAB, 'x', 0xBB};
    enum breaks_kind kinds[longest];
    kinds_of(text, sizeof text / sizeof text[0], kinds);
    CHECK_EQ_U64(test, kinds[1], breaks_none);
    CHECK_EQ_U64(test, kinds[2], breaks_none);
    CHECK_EQ_U64(test, kinds[4], breaks_allowed);
    CHECK_EQ_U64(test, kinds[5], breaks_none);
    CHECK_EQ_U64(test, kinds[9], breaks_none);
    CHECK_EQ_U64(test, kinds[10], breaks_none);
    CHECK_EQ_U64(test, kinds[13], breaks_none);
    CHECK_EQ_U64(test, kinds[14], breaks_none);
}

static void newlines_are_mandatory(ctest_t *test) {
    const uint32_t text[] = {'a', '\r', '\n', 'b', '\n', '\n', 0xA0, 'c', 0x0301, ' ', 0x0436};
    enum breaks_kind kinds[longest];
    kinds_of(text, sizeof text / sizeof text[0], kinds);
    CHECK_EQ_U64(test, kinds[1], breaks_none);
    CHECK_EQ_U64(test, kinds[2], breaks_none);
    CHECK_EQ_U64(test, kinds[3], breaks_mandatory);
    CHECK_EQ_U64(test, kinds[5], breaks_mandatory);
    CHECK_EQ_U64(test, kinds[6], breaks_mandatory);
    CHECK_EQ_U64(test, kinds[7], breaks_none);
    CHECK_EQ_U64(test, kinds[8], breaks_none);
    CHECK_EQ_U64(test, kinds[10], breaks_allowed);
}

static void clusters_keep_marks_and_crlf(ctest_t *test) {
    CHECK(test, !breaks_cluster_boundary('e', 0x0301));
    CHECK(test, !breaks_cluster_boundary('\r', '\n'));
    CHECK(test, breaks_cluster_boundary('a', 'b'));
    CHECK(test, breaks_cluster_boundary('\n', 0x0301));
    CHECK(test, breaks_cluster_boundary(0x0436, 0x03B1));
}

CTEST_SUITE("breaks",
            { "words_break_after_spaces", words_break_after_spaces },
            { "numbers_and_quotes_stay_whole", numbers_and_quotes_stay_whole },
            { "newlines_are_mandatory", newlines_are_mandatory },
            { "clusters_keep_marks_and_crlf", clusters_keep_marks_and_crlf })
