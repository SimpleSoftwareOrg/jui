#include "ctest/ctest.h"
#include "platform/linux/fallback/fallback.h"
#include "tools/fonts/chunks/roboto_regular_latin.h"

enum { codepoint_letter = 0x41, codepoint_armenian = 0x0532, codepoint_tiny = 0x01 };

static struct font_face face;

static bool opened(void) {
    return font_open(&face, roboto_regular_latin, (uint32_t)roboto_regular_latin_len);
}

static void a_letter_of_the_face_is_drawable(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, fallback_usable(&face, codepoint_letter));
}

static void a_codepoint_the_face_lacks_is_not(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, !fallback_usable(&face, codepoint_armenian));
    CHECK(test, !fallback_usable(&face, codepoint_tiny));
}

CTEST_SUITE("linux_fallback", {"a_letter_of_the_face_is_drawable", a_letter_of_the_face_is_drawable},
            {"a_codepoint_the_face_lacks_is_not", a_codepoint_the_face_lacks_is_not})
