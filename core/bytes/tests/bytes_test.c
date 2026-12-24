#include "core/bytes/bytes.h"
#include "ctest/ctest.h"

static const uint64_t mix_basis = 14695981039346656037u;

static void points_count_once_per_character(ctest_t *test) {
    JuiBytes text = jui_bytes_of("a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80z");
    CHECK_EQ_U64(test, jui_bytes_points(jui_bytes_of("")), 0);
    CHECK_EQ_U64(test, jui_bytes_points(text), 5);
    CHECK_EQ_U64(test, jui_bytes_points_before(text, 0), 0);
    CHECK_EQ_U64(test, jui_bytes_points_before(text, 3), 2);
    CHECK_EQ_U64(test, jui_bytes_points_before(text, 4), 3);
    CHECK_EQ_U64(test, jui_bytes_points_before(text, 99), 5);
}

static void a_point_is_found_at_its_first_byte(ctest_t *test) {
    JuiBytes text = jui_bytes_of("a\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80z");
    static const uint32_t places[] = {0, 1, 3, 6, 10, 11, 11};
    for (uint32_t i = 0; i < sizeof places / sizeof places[0]; i++) {
        CHECK_EQ_U64(test, jui_bytes_point_at(text, i), places[i]);
    }
    CHECK_EQ_U64(test, jui_bytes_point_at(jui_bytes_of(""), 0), 0);
    CHECK_EQ_U64(test, jui_bytes_point_at(text, UINT32_MAX), text.length);
}

static void every_byte_of_a_long_text_counts_once(ctest_t *test) {
    JuiBytes text = jui_bytes_of("abcdefgh\xf0\x9f\x98\x80" "abcdef\xe2\x82\xac" "abcdefghijk\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9 end\x80");
    uint32_t points = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        CHECK_EQ_U64(test, jui_bytes_points_before(text, i), points);
        if ((text.bytes[i] & 0xC0) != 0x80) {
            CHECK_EQ_U64(test, jui_bytes_point_at(text, points), i);
            points++;
        }
    }
    CHECK_EQ_U64(test, jui_bytes_points(text), points);
    CHECK_EQ_U64(test, jui_bytes_point_at(text, points), text.length);
}

static void a_word_is_the_whole_text(ctest_t *test) {
    CHECK(test, jui_bytes_is(jui_bytes_of("warning"), "warning"));
    CHECK(test, !jui_bytes_is(jui_bytes_of("warn"), "warning"));
    CHECK(test, !jui_bytes_is(jui_bytes_of("warning"), "warn"));
    CHECK(test, !jui_bytes_is(jui_bytes_of("warninG"), "warning"));
    CHECK(test, jui_bytes_is((JuiBytes){0, 0}, ""));
    CHECK(test, !jui_bytes_is((JuiBytes){0, 0}, "a"));
}

static void a_word_is_found_among_others(ctest_t *test) {
    static const char *const words[] = {"one", "two", "three"};
    CHECK_EQ_U64(test, jui_bytes_among(jui_bytes_of("one"), words, 3), 0);
    CHECK_EQ_U64(test, jui_bytes_among(jui_bytes_of("three"), words, 3), 2);
    CHECK_EQ_U64(test, jui_bytes_among(jui_bytes_of("three"), words, 2), 2);
    CHECK_EQ_U64(test, jui_bytes_among(jui_bytes_of("thre"), words, 3), 3);
}

static void hashes_are_fnv(ctest_t *test) {
    CHECK_EQ_U64(test, jui_bytes_hash(jui_bytes_of("")), 0x811c9dc5u);
    CHECK_EQ_U64(test, jui_bytes_hash(jui_bytes_of("foobar")), 0xbf9cf968u);
    CHECK(test, jui_bytes_hash(jui_bytes_of("grid")) != jui_bytes_hash(jui_bytes_of("grie")));
    CHECK_EQ_U64(test, jui_bytes_mix(mix_basis, jui_bytes_of("")), mix_basis);
    CHECK_EQ_U64(test, jui_bytes_mix(mix_basis, jui_bytes_of("foobar")), 0x85944171f73967e8u);
}

CTEST_SUITE("bytes",
            { "points_count_once_per_character", points_count_once_per_character },
            { "a_point_is_found_at_its_first_byte", a_point_is_found_at_its_first_byte },
            { "every_byte_of_a_long_text_counts_once", every_byte_of_a_long_text_counts_once },
            { "a_word_is_the_whole_text", a_word_is_the_whole_text },
            { "a_word_is_found_among_others", a_word_is_found_among_others },
            { "hashes_are_fnv", hashes_are_fnv })
