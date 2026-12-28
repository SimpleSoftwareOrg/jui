#include <string.h>

#include "ctest/ctest.h"
#include "core/host/host.h"
#include "core/sdk/sdk.h"
#include "theme/theme.h"

static JuiBytes text(const char *value) {
    JuiBytes bytes = {(const uint8_t *)value, (uint32_t)strlen(value)};
    return bytes;
}

static void one_line_without_limit(ctest_t *test) {
    SdkSize size = jui_host_text_size(text("Hello world"), sdk_style_body, 0);
    CHECK_EQ_U64(test, sdk_width(size), 88);
    CHECK_EQ_U64(test, sdk_height(size), 22);
}

static void wraps_at_spaces(ctest_t *test) {
    SdkSize size = jui_host_text_size(text("Hello world again"), sdk_style_body, 100);
    CHECK_EQ_U64(test, sdk_width(size), 88);
    CHECK_EQ_U64(test, sdk_height(size), 44);
}

static void counts_code_points(ctest_t *test) {
    SdkSize size = jui_host_text_size(text("\xd0\x9a\xd0\xb0"), sdk_style_caption, 0);
    CHECK_EQ_U64(test, sdk_width(size), 14);
    CHECK_EQ_U64(test, jui_host_text_size(text("\xd0\x9a\xd0\xb0"), sdk_style_caption | sdk_tone_warning << sdk_text_tone_shift, 0), size);
    CHECK_EQ_U64(test, jui_host_text_offset(text("\xd0\x9a\xd0\xb0"), sdk_style_body, 1), 8);
}

static void index_rounds_to_nearest(ctest_t *test) {
    CHECK_EQ_U64(test, jui_host_text_index(text("abcd"), sdk_style_body, 11), 1);
    CHECK_EQ_U64(test, jui_host_text_index(text("abcd"), sdk_style_body, 13), 2);
    CHECK_EQ_U64(test, jui_host_text_index(text("abcd"), sdk_style_body, 999), 4);
}

static void tokens_are_ant_light(ctest_t *test) {
    CHECK_EQ_U64(test, jui_host_token(sdk_token_control_height), 32);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_card_radius), 6);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_color_primary), 0x1677ffff);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_control_padding), 15);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_count), 0);
}

static void a_phone_floors_the_control_height_at_44(ctest_t *test) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMPACT));
    uint32_t compact = jui_host_token(sdk_token_control_height);
    jui_host_phone(true);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_control_height), 44);
    jui_host_phone(false);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_control_height), compact);
    CHECK(test, compact < 44);
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void preferences_pick_the_mode(ctest_t *test) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_DARK, JUI_THEME_CONTRAST_HIGH, JUI_THEME_MOTION_REDUCED, 150));
    CHECK(test, jui_host_token(sdk_token_color_container) != 0xffffffff);
    CHECK(test, !jui_host_preferences(JUI_THEME_MODE_COUNT, 0, 0, 100));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, 100));
    CHECK_EQ_U64(test, jui_host_token(sdk_token_color_container), 0xffffffff);
}

static void theme_switches_to_dark(ctest_t *test) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK(test, jui_host_token(sdk_token_color_container) != 0xffffffff);
    CHECK(test, !jui_host_theme(JUI_THEME_ID_COUNT, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMPACT));
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK_EQ_U64(test, jui_host_token(sdk_token_color_container), 0xffffffff);
}

static uint32_t styles_without_height(uint32_t theme, uint32_t density, uint32_t scale) {
    uint32_t without = jui_host_theme(theme, JUI_THEME_MODE_LIGHT, density) && jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale) ? 0 : 1;
    for (uint32_t style = 0; style < sdk_style_count; style++) {
        without += sdk_height(jui_host_text_size(text("a"), style, 0)) == 0 ? 1 : 0;
    }
    return without + (jui_host_token(sdk_token_line_height_body) == 0 ? 1 : 0) + (jui_host_token(sdk_token_line_height_caption) == 0 ? 1 : 0);
}

static bool heading_is_larger(uint32_t theme, uint32_t density, uint32_t scale) {
    bool set = jui_host_theme(theme, JUI_THEME_MODE_LIGHT, density) && jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, scale);
    uint32_t sixths = theme == JUI_THEME_ID_WORK ? 5 : 6;
    return set && jui_host_token(sdk_token_font_size_heading) * 5 >= jui_host_token(sdk_token_font_size_body) * sixths &&
           jui_host_token(sdk_token_font_size_title) * 5 >= jui_host_token(sdk_token_font_size_body) * 6 &&
           jui_host_token(sdk_token_line_height_heading) > jui_host_token(sdk_token_font_size_heading);
}

static void a_heading_is_larger_than_the_text_in_every_theme(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
            CHECK(test, heading_is_larger(theme, density, 100));
            CHECK(test, heading_is_larger(theme, density, 200));
        }
    }
    CHECK(test, heading_is_larger(JUI_THEME_ID_ANT, JUI_THEME_DENSITY_COMFORTABLE, 100));
}

static void a_line_is_never_without_height(ctest_t *test) {
    static const uint32_t scales[] = {0, 1, 100, 150, 200, 1000};
    uint32_t without = 0;
    for (uint32_t i = 0; i < sizeof scales / sizeof scales[0]; i++) {
        for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
            for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
                without += styles_without_height(theme, density, scales[i]);
            }
        }
    }
    CHECK_EQ_U64(test, without, 0);
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, 0, 0, 100));
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
}

static void wrapped_carets_follow_the_lines(ctest_t *test) {
    JuiBytes wrapped = text("Hello world again");
    CHECK_EQ_U64(test, jui_host_text_point(wrapped, sdk_style_body, 100, 6), sdk_point(48, 0));
    CHECK_EQ_U64(test, jui_host_text_point(wrapped, sdk_style_body, 100, 12), sdk_point(0, 22));
    CHECK_EQ_U64(test, jui_host_text_point(wrapped, sdk_style_body, 100, 17), sdk_point(40, 22));
    CHECK_EQ_U64(test, jui_host_text_hit(wrapped, sdk_style_body, 100, sdk_point(2, 30)), 12);
    CHECK_EQ_U64(test, jui_host_text_hit(wrapped, sdk_style_body, 100, sdk_point(999, 30)), 17);
    CHECK_EQ_U64(test, jui_host_text_hit(wrapped, sdk_style_body, 100, sdk_point(999, 0)), 11);
    CHECK_EQ_U64(test, jui_host_text_hit(wrapped, sdk_style_body, 100, sdk_point(50, 0)), 6);
}

static void a_long_word_breaks_between_letters(ctest_t *test) {
    JuiBytes word = text("up \xd0\x9a\xd0\xb0\xd0\x9a\xd0\xb0\xd0\x9a\xd0\xb0 it");
    CHECK_EQ_U64(test, jui_host_text_size(word, sdk_style_body, 32), sdk_size(32, 88));
    CHECK_EQ_U64(test, jui_host_text_point(word, sdk_style_body, 32, 3), sdk_point(0, 22));
    CHECK_EQ_U64(test, jui_host_text_point(word, sdk_style_body, 32, 7), sdk_point(0, 44));
    CHECK_EQ_U64(test, jui_host_text_point(word, sdk_style_body, 32, 10), sdk_point(0, 66));
    CHECK_EQ_U64(test, jui_host_text_hit(word, sdk_style_body, 32, sdk_point(999, 30)), 6);
    CHECK_EQ_U64(test, jui_host_text_size(text("abc"), sdk_style_body, 1), sdk_size(8, 66));
}

static void theme_state_roundtrips_and_rejects_invalid(ctest_t *test) {
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMPACT));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_DARK, JUI_THEME_CONTRAST_HIGH, JUI_THEME_MOTION_REDUCED, 150));
    jui_host_phone(true);
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    jui_host_phone(false);
    JuiHostTheme bad = saved;
    bad.theme = JUI_THEME_ID_COUNT;
    CHECK(test, !jui_host_theme_restore(&bad));
    CHECK_EQ_U64(test, jui_host_theme_id(), JUI_THEME_ID_ANT);
    CHECK(test, jui_host_theme_restore(&saved));
    CHECK_EQ_U64(test, jui_host_theme_id(), JUI_THEME_ID_MATERIAL);
    CHECK_EQ_U64(test, jui_host_mode(), JUI_THEME_MODE_DARK);
    CHECK_EQ_U64(test, jui_host_token(sdk_token_control_height), 44);
    JuiHostTheme reset = {JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE, 0, 0, 0, JUI_THEME_SCALE_PERCENT_MIN};
    CHECK(test, jui_host_theme_restore(&reset));
}

CTEST_SUITE("host_stub",
            { "one_line_without_limit", one_line_without_limit },
            { "a_phone_floors_the_control_height_at_44", a_phone_floors_the_control_height_at_44 },
            { "wraps_at_spaces", wraps_at_spaces },
            { "a_long_word_breaks_between_letters", a_long_word_breaks_between_letters },
            { "counts_code_points", counts_code_points },
            { "index_rounds_to_nearest", index_rounds_to_nearest },
            { "tokens_are_ant_light", tokens_are_ant_light },
            { "theme_switches_to_dark", theme_switches_to_dark },
            { "a_line_is_never_without_height", a_line_is_never_without_height },
            { "a_heading_is_larger_than_the_text_in_every_theme", a_heading_is_larger_than_the_text_in_every_theme },
            { "preferences_pick_the_mode", preferences_pick_the_mode },
            { "theme_state_roundtrips_and_rejects_invalid", theme_state_roundtrips_and_rejects_invalid },
            { "wrapped_carets_follow_the_lines", wrapped_carets_follow_the_lines })
