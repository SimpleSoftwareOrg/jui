#include "core/host/fonts.h"
#include "ctest/ctest.h"
#include "tools/fonts/chunks/noto_mono_regular_latin.h"
#include "tools/fonts/chunks/noto_regular_cyrillic.h"
#include "tools/fonts/chunks/noto_regular_greek.h"
#include "tools/fonts/chunks/noto_regular_latin.h"

static void fallback_joins_the_family(ctest_t *test) {
    jui_fonts_reset(0);
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    CHECK_EQ_U64(test, jui_fonts_current().regular->count, 1);
    CHECK(test, jui_fonts_add(jui_font_noto_fallback, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK(test, jui_fonts_present(jui_font_noto_fallback));
    CHECK_EQ_U64(test, jui_fonts_current().regular->count, 2);
    CHECK(test, jui_fonts_current().strong != 0);
    CHECK_EQ_U64(test, jui_fonts_current().strong->count, 1);
    CHECK(test, !jui_fonts_add(jui_font_noto_fallback, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK(test, !jui_fonts_add(jui_font_file_count, noto_regular_latin, (uint32_t)noto_regular_latin_len));
}

static void more_fallback_families_follow_the_first(ctest_t *test) {
    jui_fonts_reset(0);
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    CHECK(test, jui_fonts_add(jui_font_noto_fallback_more + 1, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK_EQ_U64(test, jui_fonts_current().regular->count, 2);
    CHECK(test, jui_fonts_add(jui_font_noto_fallback, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK(test, jui_fonts_add(jui_font_noto_fallback_more, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK_EQ_U64(test, jui_fonts_current().regular->count, 4);
    CHECK(test, !jui_fonts_add(jui_font_file_count, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
}

static void every_fallback_joins_after_all_scripts(ctest_t *test) {
    jui_fonts_reset(0);
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    CHECK(test, jui_fonts_add(jui_font_noto_regular + 1, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK(test, jui_fonts_add(jui_font_noto_regular + 2, noto_regular_greek, (uint32_t)noto_regular_greek_len));
    CHECK(test, jui_fonts_add(jui_font_noto_fallback, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    for (uint32_t more = 0; more < jui_font_fallback_more_count; more++) {
        CHECK(test, jui_fonts_add(jui_font_noto_fallback_more + more, noto_regular_greek, (uint32_t)noto_regular_greek_len));
    }
    CHECK_EQ_U64(test, jui_fonts_current().regular->count, 3 + 1 + jui_font_fallback_more_count);
}

static void the_other_family_keeps_its_own(ctest_t *test) {
    jui_fonts_reset(0);
    CHECK(test, jui_fonts_add(jui_font_roboto_fallback, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK(test, jui_fonts_current().regular == 0);
}

static void code_font_puts_mono_first(ctest_t *test) {
    jui_fonts_reset(0);
    CHECK(test, jui_fonts_add(jui_font_mono, noto_mono_regular_latin, (uint32_t)noto_mono_regular_latin_len));
    CHECK(test, jui_fonts_current().regular == 0);
    CHECK_EQ_U64(test, jui_fonts_current().code->count, 1);
    CHECK(test, jui_fonts_add(jui_font_noto_regular, noto_regular_latin, (uint32_t)noto_regular_latin_len));
    CHECK(test, jui_fonts_add(jui_font_noto_fallback, noto_regular_cyrillic, (uint32_t)noto_regular_cyrillic_len));
    CHECK_EQ_U64(test, jui_fonts_current().code->count, 3);
    CHECK(test, jui_fonts_current().code->faces[0] != jui_fonts_current().regular->faces[0]);
    CHECK(test, jui_fonts_current().code->faces[1] == jui_fonts_current().regular->faces[0]);
    CHECK(test, jui_fonts_add(jui_font_roboto_regular, noto_regular_greek, (uint32_t)noto_regular_greek_len));
    CHECK_EQ_U64(test, jui_fonts_current().code->count, 3);
    CHECK(test, !jui_fonts_add(jui_font_mono + jui_font_mono_count, noto_regular_latin, (uint32_t)noto_regular_latin_len));
}

CTEST_SUITE("fonts",
            { "fallback_joins_the_family", fallback_joins_the_family },
            { "more_fallback_families_follow_the_first", more_fallback_families_follow_the_first },
            { "every_fallback_joins_after_all_scripts", every_fallback_joins_after_all_scripts },
            { "the_other_family_keeps_its_own", the_other_family_keeps_its_own },
            { "code_font_puts_mono_first", code_font_puts_mono_first })
