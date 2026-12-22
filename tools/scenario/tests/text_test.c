#define _POSIX_C_SOURCE 200809L

#include <stdlib.h>
#include <string.h>

#include "tools/scenario/fonts/fonts.h"
#include "core/host/fonts.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "theme/theme.h"

static JuiBytes text(const char *value) {
    JuiBytes bytes = {(const uint8_t *)value, (uint32_t)strlen(value)};
    return bytes;
}

static void measures_with_the_theme_font(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, scenario_fonts_load());
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    SdkSize size = jui_host_text_size(text("Hello world"), sdk_style_body, 0);
    CHECK(test, sdk_width(size) > 50 && sdk_width(size) < 120);
    CHECK_EQ_U64(test, sdk_height(size), jui_host_token(sdk_token_line_height_body));
    SdkSize strong = jui_host_text_size(text("Hello world"), sdk_style_strong, 0);
    CHECK(test, sdk_width(strong) > sdk_width(size));
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK(test, sdk_width(jui_host_text_size(text("Hello world"), sdk_style_body, 0)) != sdk_width(size));
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void wraps_to_the_width(ctest_t *test) {
    SdkSize one = jui_host_text_size(text("Hello world again"), sdk_style_body, 0);
    SdkSize two = jui_host_text_size(text("Hello world again"), sdk_style_body, sdk_width(one) * 2 / 3);
    CHECK_EQ_U64(test, sdk_height(two), 2 * sdk_height(one));
    CHECK(test, sdk_width(two) <= sdk_width(one) * 2 / 3);
    CHECK_EQ_U64(test, sdk_width(jui_host_text_size(text(""), sdk_style_body, 0)), 0);
}

static void carets_and_hits_agree(ctest_t *test) {
    JuiBytes word = text("\xd0\x9a\xd0\xb0tal");
    uint32_t previous = 0;
    for (uint32_t index = 1; index <= 5; index++) {
        uint32_t offset = jui_host_text_offset(word, sdk_style_body, index);
        CHECK(test, offset > previous);
        CHECK_EQ_U64(test, jui_host_text_index(word, sdk_style_body, offset), index);
        previous = offset;
    }
    CHECK_EQ_U64(test, jui_host_text_index(word, sdk_style_body, 1000), 5);
}

static void fonts_follow_the_theme(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, scenario_fonts_load());
    struct paint_fonts ant = jui_fonts_current();
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE));
    struct paint_fonts material = jui_fonts_current();
    CHECK(test, ant.regular != material.regular);
    CHECK(test, ant.icons == material.icons);
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void code_columns_line_up(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK(test, scenario_fonts_load());
    for (uint32_t theme = JUI_THEME_ID_ANT; theme < JUI_THEME_ID_COUNT; theme++) {
        CHECK(test, jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
        SdkSize narrow = jui_host_text_size(text("iiii"), sdk_style_code, 0);
        CHECK(test, sdk_width(narrow) > 0);
        CHECK_EQ_U64(test, sdk_width(jui_host_text_size(text("WWWW"), sdk_style_code, 0)), sdk_width(narrow));
        CHECK_EQ_U64(test, sdk_width(jui_host_text_size(text("\xd0\x96\xd0\x96\xd0\x96\xd0\x96"), sdk_style_code, 0)), sdk_width(narrow));
        CHECK(test, sdk_width(jui_host_text_size(text("iiii"), sdk_style_body, 0)) < sdk_width(narrow));
        CHECK_EQ_U64(test, sdk_height(narrow), jui_host_token(sdk_token_line_height_body));
    }
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void the_web_gap_leaves_out_the_mono_chunks_only(ctest_t *test) {
    jui_fonts_reset(NULL);
    CHECK_EQ_I64(test, setenv("JUI_WEB_FONT_GAP", "1", 1), 0);
    CHECK(test, scenario_fonts_load());
    for (uint32_t file = 0; file <= jui_font_icons; file++) {
        CHECK(test, jui_fonts_present(file));
    }
    CHECK(test, !jui_fonts_present(jui_font_mono) && !jui_fonts_present(jui_font_mono + 1));
    CHECK_EQ_I64(test, unsetenv("JUI_WEB_FONT_GAP"), 0);
    jui_fonts_reset(NULL);
    CHECK(test, scenario_fonts_load());
    CHECK(test, jui_fonts_present(jui_font_mono) && jui_fonts_present(jui_font_mono + 1));
}

CTEST_SUITE("host_text",
            { "measures_with_the_theme_font", measures_with_the_theme_font },
            { "wraps_to_the_width", wraps_to_the_width },
            { "carets_and_hits_agree", carets_and_hits_agree },
            { "fonts_follow_the_theme", fonts_follow_the_theme },
            { "code_columns_line_up", code_columns_line_up },
            { "the_web_gap_leaves_out_the_mono_chunks_only", the_web_gap_leaves_out_the_mono_chunks_only })
