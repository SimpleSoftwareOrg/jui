#include "ctest/ctest.h"
#include "core/host/fonts.h"
#include "platform/linux/app/src/font_files.h"
#include "theme/theme_axes.h"

static void chunks_keep_the_core_numbers(ctest_t *test) {
    for (uint32_t file = 0; file < app_font_chunks; file++) {
        CHECK_EQ_U64(test, app_font_core_file(file), file);
    }
    CHECK_EQ_U64(test, app_font_core_file(app_font_chunks), jui_font_mono);
    CHECK_EQ_U64(test, app_font_core_file(app_font_chunks + 1), jui_font_mono + 1);
    CHECK_EQ_U64(test, app_font_core_file(app_font_files), jui_font_file_count);
}

static void prefixes_name_each_chunk(ctest_t *test) {
    CHECK_EQ_STR(test, app_font_prefix(0), "noto-sans-regular-latin-");
    CHECK_EQ_STR(test, app_font_prefix(jui_font_icons), "icons-material-");
    CHECK_EQ_STR(test, app_font_prefix(app_font_chunks), "noto-sans-mono-regular-latin-");
    CHECK_EQ_STR(test, app_font_prefix(app_font_files - 1), "noto-sans-mono-regular-cyrillic-");
    CHECK_EQ_STR(test, app_font_prefix(app_font_files), "");
}

static void each_theme_wants_its_family_the_icons_and_the_mono(ctest_t *test) {
    CHECK(test, app_font_wanted(jui_font_noto_regular, JUI_THEME_ID_ANT));
    CHECK(test, !app_font_wanted(jui_font_roboto_regular, JUI_THEME_ID_ANT));
    CHECK(test, app_font_wanted(jui_font_roboto_strong + 2, JUI_THEME_ID_MATERIAL));
    CHECK(test, !app_font_wanted(jui_font_noto_strong, JUI_THEME_ID_MATERIAL));
    for (uint32_t theme = JUI_THEME_ID_ANT; theme < JUI_THEME_ID_COUNT; theme++) {
        CHECK(test, app_font_wanted(jui_font_icons, theme));
        CHECK(test, app_font_wanted(app_font_chunks, theme));
        CHECK(test, app_font_wanted(app_font_files - 1, theme));
        CHECK(test, !app_font_wanted(app_font_files, theme));
    }
}

CTEST_SUITE("font_files",
            { "chunks_keep_the_core_numbers", chunks_keep_the_core_numbers },
            { "prefixes_name_each_chunk", prefixes_name_each_chunk },
            { "each_theme_wants_its_family_the_icons_and_the_mono", each_theme_wants_its_family_the_icons_and_the_mono })
