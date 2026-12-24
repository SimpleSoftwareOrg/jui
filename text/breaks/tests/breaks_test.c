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

static uint32_t clusters_in(const uint32_t *text, uint32_t count) {
    struct breaks_cluster state = {.started = false};
    uint32_t clusters = 0;
    for (uint32_t index = 0; index < count; index++) {
        clusters += breaks_cluster_next(&state, text[index]) ? 1 : 0;
    }
    return clusters;
}

static void sequences_of_pictures_are_one_cluster(ctest_t *test) {
    const uint32_t family[] = {0x1F468, 0x200D, 0x1F469, 0x200D, 0x1F467, 'a'};
    const uint32_t thumb[] = {0x1F44D, 0x1F3FD, 0x1F44D};
    const uint32_t heart[] = {0x2764, 0xFE0F, ' '};
    const uint32_t flags[] = {0x1F1E7, 0x1F1EC, 0x1F1E9, 0x1F1EA, 0x1F1E7};
    const uint32_t keycap[] = {0x31, 0xFE0F, 0x20E3, 0x32};
    const uint32_t letters[] = {'a', 0x200D, 'b'};
    const uint32_t england[] = {0x1F3F4, 0xE0067, 0xE0062, 0xE0065, 0xE006E, 0xE0067, 0xE007F, 'a'};
    CHECK_EQ_U64(test, clusters_in(england, sizeof england / sizeof england[0]), 2);
    CHECK_EQ_U64(test, clusters_in(keycap, sizeof keycap / sizeof keycap[0]), 2);
    CHECK_EQ_U64(test, clusters_in(family, sizeof family / sizeof family[0]), 2);
    CHECK_EQ_U64(test, clusters_in(thumb, sizeof thumb / sizeof thumb[0]), 2);
    CHECK_EQ_U64(test, clusters_in(heart, sizeof heart / sizeof heart[0]), 2);
    CHECK_EQ_U64(test, clusters_in(flags, sizeof flags / sizeof flags[0]), 3);
    CHECK_EQ_U64(test, clusters_in(letters, sizeof letters / sizeof letters[0]), 2);
}

CTEST_SUITE("breaks",
            { "sequences_of_pictures_are_one_cluster", sequences_of_pictures_are_one_cluster },
            { "words_break_after_spaces", words_break_after_spaces },
            { "numbers_and_quotes_stay_whole", numbers_and_quotes_stay_whole },
            { "newlines_are_mandatory", newlines_are_mandatory },
            { "clusters_keep_marks_and_crlf", clusters_keep_marks_and_crlf })
