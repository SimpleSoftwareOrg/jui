#include <string.h>

#include "ctest/ctest.h"
#include "icons/src/internal.h"

static struct text_span span_of(const char *text, uint32_t length) {
    struct text_span span = {(const uint8_t *)text, length};
    return span;
}

static void every_name_finds_itself(ctest_t *test) {
    for (uint32_t icon = 0; icon < icons_count; icon++) {
        CHECK_EQ_U64(test, icons_find(span_of(icons_names[icon].text, icons_names[icon].length)), icon);
    }
}

static void unknown_names_fall_back_to_help(ctest_t *test) {
    CHECK_EQ_STR(test, icons_names[icons_fallback].text, "help");
    CHECK_EQ_U64(test, icons_find(span_of("helpx", 5)), icons_fallback);
    CHECK_EQ_U64(test, icons_find(span_of("hel", 3)), icons_fallback);
    CHECK_EQ_U64(test, icons_find(span_of("", 0)), icons_fallback);
    CHECK_EQ_U64(test, icons_find(span_of("Home", 4)), icons_fallback);
}

static void catalogue_names_keep_their_order(ctest_t *test) {
    CHECK_EQ_U64(test, icons_find(span_of("accountCircle", 13)), 0);
    CHECK_EQ_U64(test, icons_find(span_of("home", 4)), 20);
    CHECK_EQ_U64(test, icons_find(span_of("warning", 7)), 58);
    CHECK_EQ_U64(test, icons_find(span_of("expandMore", 10)), 59);
    CHECK_EQ_U64(test, icons_find(span_of("expandLess", 10)), 60);
    CHECK_EQ_U64(test, icons_find(span_of("chevronRight", 12)), 61);
    CHECK_EQ_U64(test, icons_find(span_of("localBar", 8)), icons_count - 1);
}

static void codepoints_follow_the_index(ctest_t *test) {
    CHECK_EQ_U64(test, icons_codepoint(0), icons_first_codepoint);
    CHECK_EQ_U64(test, icons_codepoint(icons_count - 1), icons_first_codepoint + icons_count - 1);
    CHECK_EQ_U64(test, icons_codepoint(icons_count), icons_first_codepoint + icons_fallback);
}

static void utf8_spells_the_codepoint(ctest_t *test) {
    for (uint32_t icon = 0; icon < icons_count; icon++) {
        struct text_span span = {icons_names[icon].utf8, icons_utf8_length};
        uint32_t offset = 0;
        CHECK_EQ_U64(test, text_decode(span, &offset), icons_codepoint(icon));
        CHECK_EQ_U64(test, offset, icons_utf8_length);
    }
}

static void the_drawn_letter_is_the_one_in_the_table(ctest_t *test) {
    for (uint32_t icon = 0; icon < icons_count; icon++) {
        struct icons_letter letter = icons_spelled(icon);
        CHECK(test, memcmp(letter.utf8, icons_names[icon].utf8, sizeof letter.utf8) == 0);
    }
    struct icons_letter unknown = icons_spelled(icons_count);
    CHECK(test, memcmp(unknown.utf8, icons_names[icons_fallback].utf8, sizeof unknown.utf8) == 0);
}

CTEST_SUITE("icons",
            {"the_drawn_letter_is_the_one_in_the_table", the_drawn_letter_is_the_one_in_the_table},
            {"utf8_spells_the_codepoint", utf8_spells_the_codepoint},
            {"every_name_finds_itself", every_name_finds_itself},
            {"unknown_names_fall_back_to_help", unknown_names_fall_back_to_help},
            {"catalogue_names_keep_their_order", catalogue_names_keep_their_order},
            {"codepoints_follow_the_index", codepoints_follow_the_index})
