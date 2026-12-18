#include "ctest/ctest.h"
#include "theme/theme.h"

enum { MODE_BYTE_BUDGET = 2560 };

static const jui_theme_mode *light(void) {
    return jui_theme_find(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
}

static const jui_theme_mode *dark(void) {
    return jui_theme_find(JUI_THEME_ID_ANT, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
}

static void a_mode_fits_its_budget(ctest_t *test) {
    CHECK(test, sizeof(jui_theme_mode) <= MODE_BYTE_BUDGET);
}

static void ant_light_and_dark_are_registered(ctest_t *test) {
    CHECK(test, light() != NULL);
    CHECK(test, dark() != NULL);
    CHECK(test, light() != dark());
    CHECK_EQ_U64(test, light()->mode, JUI_THEME_MODE_LIGHT);
    CHECK_EQ_U64(test, dark()->mode, JUI_THEME_MODE_DARK);
}

static void unknown_modes_are_not_found(ctest_t *test) {
    CHECK(test, jui_theme_find(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMPACT) == NULL);
    CHECK(test, jui_theme_find(JUI_THEME_ID_COUNT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE) == NULL);
}

static void light_colours_are_the_published_ant_tokens(ctest_t *test) {
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_PRIMARY), 0x1677ffffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_BG_CONTAINER), 0xffffffffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_BG_LAYOUT), 0xf5f5f5ffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_TEXT), 0x000000e0u);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_ERROR), 0xff4d4fffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_BORDER), 0xd9d9d9ffu);
}

static void dark_colours_are_the_published_ant_tokens(ctest_t *test) {
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_PRIMARY), 0x1668dcffu);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_BG_CONTAINER), 0x141414ffu);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_BG_ELEVATED), 0x1f1f1fffu);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_TEXT), 0xffffffd9u);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_BORDER), 0x424242ffu);
}

static void metrics_are_the_published_ant_tokens(ctest_t *test) {
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_FONT_SIZE), 14);
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_CONTROL_HEIGHT), 32);
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_BORDER_RADIUS), 6);
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_LINE_HEIGHT), 1571);
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_FONT_SIZE_HEADING1), 38);
    CHECK_EQ_I64(test, jui_theme_metric(dark(), JUI_THEME_METRIC_PADDING_LG), 24);
}

static void shadows_carry_three_layers(ctest_t *test) {
    const jui_theme_shadow *shadow = jui_theme_shadow_of(light(), JUI_THEME_SHADOW_BOX_SHADOW);
    CHECK(test, shadow != NULL);
    CHECK_EQ_I64(test, shadow->layer[0].offset_y, 6);
    CHECK_EQ_I64(test, shadow->layer[0].blur, 16);
    CHECK_EQ_I64(test, shadow->layer[1].spread, -4);
    CHECK_EQ_U64(test, shadow->layer[2].colour, 0x0000000du);
}

static void out_of_range_reads_are_neutral(ctest_t *test) {
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_COUNT), 0);
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_COUNT), 0);
    CHECK(test, jui_theme_shadow_of(light(), JUI_THEME_SHADOW_COUNT) == NULL);
    CHECK_EQ_U64(test, jui_theme_colour(NULL, 0), 0);
}

CTEST_SUITE("theme",
            { "a_mode_fits_its_budget", a_mode_fits_its_budget },
            { "ant_light_and_dark_are_registered", ant_light_and_dark_are_registered },
            { "unknown_modes_are_not_found", unknown_modes_are_not_found },
            { "light_colours_are_the_published_ant_tokens", light_colours_are_the_published_ant_tokens },
            { "dark_colours_are_the_published_ant_tokens", dark_colours_are_the_published_ant_tokens },
            { "metrics_are_the_published_ant_tokens", metrics_are_the_published_ant_tokens },
            { "shadows_carry_three_layers", shadows_carry_three_layers },
            { "out_of_range_reads_are_neutral", out_of_range_reads_are_neutral })
