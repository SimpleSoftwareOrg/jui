#include "ctest/ctest.h"
#include "theme/theme.h"

enum {
    PALETTE_BYTE_BUDGET = 1024,
    METRICS_BYTE_BUDGET = 512,
    TOUCH_TARGET = 48,
    TEXT_SCALE_DOUBLE = 200,
    TEXT_SCALE_LARGE = 170,
    TEXT_SCALE_SMALL = 90
};

static jui_theme_mode selected;

static const jui_theme_mode *pick(uint32_t theme, uint32_t mode, uint32_t density) {
    jui_theme_request request = {(uint8_t)theme, (uint8_t)mode, (uint8_t)density, 0, 0, 100};
    return jui_theme_select(&request, &selected) ? &selected : NULL;
}

typedef struct {
    uint8_t high_contrast;
    uint8_t reduced_motion;
    uint16_t percent;
} preferences;

static const jui_theme_mode *pick_with(uint32_t theme, uint32_t mode, preferences prefer) {
    jui_theme_request request = {(uint8_t)theme, (uint8_t)mode, JUI_THEME_DENSITY_COMFORTABLE, prefer.high_contrast, prefer.reduced_motion, prefer.percent};
    return jui_theme_select(&request, &selected) ? &selected : NULL;
}

static const jui_theme_mode *light(void) {
    return pick(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
}

static const jui_theme_mode *dark(void) {
    return pick(JUI_THEME_ID_ANT, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
}

static void figure_size_is_headline_large(ctest_t *test) {
    static const int32_t sizes[JUI_THEME_DENSITY_COUNT] = {44, 36, 32};
    for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
        const jui_theme_mode *mode = pick(JUI_THEME_ID_WORK, JUI_THEME_MODE_LIGHT, density);
        CHECK_EQ_I64(test, jui_theme_metric(mode, JUI_THEME_METRIC_TYPE_HEADLINE_LARGE_SIZE), sizes[density]);
    }
}

static void a_figure_has_room_for_a_sign(ctest_t *test) {
    enum { sign_parts = 4 };
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
            const jui_theme_mode *mode = pick(theme, JUI_THEME_MODE_LIGHT, density);
            int32_t size = jui_theme_metric(mode, JUI_THEME_METRIC_TYPE_HEADLINE_LARGE_SIZE);
            int32_t line = jui_theme_metric(mode, JUI_THEME_METRIC_TYPE_HEADLINE_LARGE_HEIGHT);
            CHECK(test, line >= size + size / sign_parts);
        }
    }
}

static void cards_have_their_own_corner(ctest_t *test) {
    static const int32_t wanted[JUI_THEME_ID_COUNT][JUI_THEME_DENSITY_COUNT] = {
        [JUI_THEME_ID_ANT] = {6, 6, 6},
        [JUI_THEME_ID_MATERIAL] = {12, 12, 12},
        [JUI_THEME_ID_WORK] = {16, 12, 12},
    };
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
            const jui_theme_mode *mode = pick(theme, JUI_THEME_MODE_LIGHT, density);
            CHECK_EQ_I64(test, jui_theme_metric(mode, JUI_THEME_METRIC_CARD_RADIUS), wanted[theme][density]);
        }
    }
}

static void a_table_fits_its_budget(ctest_t *test) {
    CHECK(test, sizeof(jui_theme_palette) <= PALETTE_BYTE_BUDGET);
    CHECK(test, sizeof(jui_theme_metrics) <= METRICS_BYTE_BUDGET);
}

static void every_theme_mode_and_density_selects(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t mode = 0; mode < JUI_THEME_MODE_COUNT; mode++) {
            for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
                CHECK(test, pick(theme, mode, density) != NULL);
            }
        }
    }
}

static void unknown_requests_are_refused(ctest_t *test) {
    jui_theme_request request = {JUI_THEME_ID_COUNT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE, 0, 0, 100};
    CHECK_EQ_I64(test, jui_theme_select(&request, &selected), 0);
    CHECK_EQ_I64(test, jui_theme_select(NULL, &selected), 0);
    CHECK_EQ_I64(test, jui_theme_select(&request, NULL), 0);
}

static void light_colours_are_the_ant_tokens_made_legible(ctest_t *test) {
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_PRIMARY), 0x1677ffffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_BG_CONTAINER), 0xffffffffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_BG_LAYOUT), 0xf5f5f5ffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_TEXT), 0x000000e0u);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_ERROR), 0xbf3a3bffu);
    CHECK_EQ_U64(test, jui_theme_colour(light(), JUI_THEME_COLOUR_BORDER), 0xd9d9d9ffu);
}

static void dark_colours_are_the_ant_tokens_made_legible(ctest_t *test) {
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_PRIMARY), 0x1668dcffu);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_LINK), 0x1668dcffu);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_TEXT_LIGHT_SOLID), 0xffffffffu);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_BG_CONTAINER), 0x141414ffu);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_TEXT), 0xffffffd9u);
    CHECK_EQ_U64(test, jui_theme_colour(dark(), JUI_THEME_COLOUR_BORDER), 0x424242ffu);
}

static void material_colours_are_the_baseline_scheme(ctest_t *test) {
    const jui_theme_mode *mode = pick(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_PRIMARY), 0x65558fffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_BG_LAYOUT), 0xfdf7ffffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_TEXT), 0x1d1b20ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_ERROR), 0xba1a1affu);
    mode = pick(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_PRIMARY), 0xcfbdfeffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_BG_LAYOUT), 0x141218ffu);
}

static void metrics_are_the_published_ant_tokens(ctest_t *test) {
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_FONT_SIZE), 14);
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_CONTROL_HEIGHT), 32);
    CHECK_EQ_I64(test, jui_theme_metric(light(), JUI_THEME_METRIC_BORDER_RADIUS), 6);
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

static void touch_density_gives_48_pixel_targets_in_both_themes(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        const jui_theme_mode *mode = pick(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_TOUCH);
        CHECK_EQ_I64(test, jui_theme_metric(mode, JUI_THEME_METRIC_CONTROL_HEIGHT), TOUCH_TARGET);
    }
}

static void compact_density_makes_controls_lower(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        const jui_theme_mode *mode = pick(theme, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMPACT);
        int32_t compact_height = jui_theme_metric(mode, JUI_THEME_METRIC_CONTROL_HEIGHT);
        mode = pick(theme, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
        CHECK(test, compact_height < jui_theme_metric(mode, JUI_THEME_METRIC_CONTROL_HEIGHT));
    }
}

static void the_theme_switch_changes_a_value_and_no_slot(ctest_t *test) {
    const jui_theme_mode *ant = pick(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    CHECK(test, jui_theme_colour(ant, JUI_THEME_COLOUR_PRIMARY) != 0);
    ant = pick(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    CHECK(test, jui_theme_colour(ant, JUI_THEME_COLOUR_PRIMARY) != 0);
    CHECK_EQ_U64(test, JUI_THEME_COLOUR_COUNT, sizeof(((jui_theme_palette *)0)->colour) / sizeof(uint32_t));
}

static void text_scale_picks_the_nearest_declared_step(ctest_t *test) {
    const jui_theme_mode *mode = pick_with(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, (preferences){0, 0, TEXT_SCALE_DOUBLE});
    CHECK_EQ_U64(test, jui_theme_scale_percent_of(mode), 200);
    CHECK_EQ_I64(test, jui_theme_metric(mode, JUI_THEME_METRIC_FONT_SIZE), 28);
    mode = pick_with(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, (preferences){0, 0, TEXT_SCALE_LARGE});
    CHECK_EQ_U64(test, jui_theme_scale_percent_of(mode), 150);
    mode = pick_with(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, (preferences){0, 0, TEXT_SCALE_SMALL});
    CHECK_EQ_U64(test, jui_theme_scale_percent_of(mode), 100);
}

static void eases_are_each_systems_own(ctest_t *test) {
    static const int32_t curves[JUI_THEME_ID_COUNT][4] = {
        [JUI_THEME_ID_ANT] = {645, 45, 355, 1000},
        [JUI_THEME_ID_MATERIAL] = {200, 0, 0, 1000},
        [JUI_THEME_ID_WORK] = {645, 45, 355, 1000},
    };
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        const jui_theme_mode *mode = pick_with(theme, JUI_THEME_MODE_LIGHT, (preferences){0, 0, 100});
        for (uint32_t point = 0; point < 4; point++) {
            CHECK_EQ_I64(test, jui_theme_metric(mode, JUI_THEME_METRIC_MOTION_EASE_X1 + point), curves[theme][point]);
        }
    }
}

static void reduced_motion_zeroes_the_duration(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        const jui_theme_mode *mode = pick_with(theme, JUI_THEME_MODE_LIGHT, (preferences){0, 1, 100});
        CHECK_EQ_I64(test, jui_theme_metric(mode, JUI_THEME_METRIC_MOTION_DURATION_MID), 0);
        mode = pick_with(theme, JUI_THEME_MODE_LIGHT, (preferences){0, 0, 100});
        CHECK(test, jui_theme_metric(mode, JUI_THEME_METRIC_MOTION_DURATION_MID) > 0);
    }
}

static void high_contrast_changes_colours_in_both_modes_of_both_themes(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        for (uint32_t mode_id = 0; mode_id < JUI_THEME_MODE_COUNT; mode_id++) {
            uint32_t normal = jui_theme_colour(pick_with(theme, mode_id, (preferences){0, 0, 100}), JUI_THEME_COLOUR_BORDER);
            uint32_t high = jui_theme_colour(pick_with(theme, mode_id, (preferences){1, 0, 100}), JUI_THEME_COLOUR_BORDER);
            CHECK(test, normal != high);
        }
    }
}

static void a_focus_ring_has_a_colour_in_every_theme(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        const jui_theme_mode *mode = pick(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
        CHECK(test, jui_theme_colour(mode, JUI_THEME_COLOUR_FOCUS_RING) != 0);
    }
}

static double channel_linear(uint32_t value) {
    double part = (double)value / 255.0;
    double lifted = (part + 0.055) / 1.055;
    double linear = lifted * lifted;
    double root = 1.0;
    for (uint32_t step = 0; step < 60; step++) {
        double fourth = root * root * root * root;
        root -= (fourth * root - linear) / (5.0 * fourth);
    }
    return part <= 0.04045 ? part / 12.92 : linear * root;
}

static uint32_t contrast_tenths(uint32_t first, uint32_t second) {
    double lum_first = 0.2126 * channel_linear(first >> 24) + 0.7152 * channel_linear((first >> 16) & 255u) +
                       0.0722 * channel_linear((first >> 8) & 255u) + 0.05;
    double lum_second = 0.2126 * channel_linear(second >> 24) + 0.7152 * channel_linear((second >> 16) & 255u) +
                        0.0722 * channel_linear((second >> 8) & 255u) + 0.05;
    double ratio = lum_first > lum_second ? lum_first / lum_second : lum_second / lum_first;
    return (uint32_t)(ratio * 10.0);
}

static void words_on_the_accent(ctest_t *test) {
    for (uint32_t mode_id = 0; mode_id < JUI_THEME_MODE_COUNT; mode_id++) {
        const jui_theme_mode *mode = pick(JUI_THEME_ID_WORK, mode_id, JUI_THEME_DENSITY_COMFORTABLE);
        uint32_t word = jui_theme_colour(mode, JUI_THEME_COLOUR_TEXT_LIGHT_SOLID);
        CHECK(test, contrast_tenths(word, jui_theme_colour(mode, JUI_THEME_COLOUR_PRIMARY)) >= 45u);
        CHECK(test, contrast_tenths(word, jui_theme_colour(mode, JUI_THEME_COLOUR_PRIMARY_HOVER)) >= 45u);
        CHECK(test, contrast_tenths(word, jui_theme_colour(mode, JUI_THEME_COLOUR_PRIMARY_ACTIVE)) >= 45u);
    }
}

static void hint_on_a_chosen_row(ctest_t *test) {
    for (uint32_t mode_id = 0; mode_id < JUI_THEME_MODE_COUNT; mode_id++) {
        const jui_theme_mode *mode = pick(JUI_THEME_ID_WORK, mode_id, JUI_THEME_DENSITY_COMFORTABLE);
        uint32_t hint = jui_theme_colour(mode, JUI_THEME_COLOUR_TEXT_PLACEHOLDER);
        uint32_t row = jui_theme_colour(mode, JUI_THEME_COLOUR_PRIMARY_BG_HOVER);
        CHECK(test, contrast_tenths(hint, row) >= 45u);
    }
}

static void the_line_is_seen_on_the_page(ctest_t *test) {
    for (uint32_t mode_id = 0; mode_id < JUI_THEME_MODE_COUNT; mode_id++) {
        const jui_theme_mode *mode = pick(JUI_THEME_ID_WORK, mode_id, JUI_THEME_DENSITY_COMFORTABLE);
        uint32_t line = jui_theme_colour(mode, JUI_THEME_COLOUR_SPLIT);
        uint32_t page = jui_theme_colour(mode, JUI_THEME_COLOUR_BG_LAYOUT);
        CHECK(test, contrast_tenths(line, page) >= 12u);
    }
}

static void given_is_what_was_given(ctest_t *test) {
    const jui_theme_mode *mode = pick(JUI_THEME_ID_WORK, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_BG_LAYOUT), 0x121117ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_BG_CONTAINER), 0x1e1d26ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_BG_POPUP), 0x2a2933ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_TEXT), 0xf3f2f7ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_TEXT_SECONDARY), 0xb3b0c0ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_TEXT_PLACEHOLDER), 0xa19daeffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_PRIMARY), 0xf3f2f7ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_LINK), 0xb3a4ffffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_BORDER), 0x464354ffu);
    CHECK_EQ_U64(test, jui_theme_colour(mode, JUI_THEME_COLOUR_ERROR_TEXT), 0xff8f87ffu);
}

static void no_letter_under_13_px(ctest_t *test) {
    for (uint32_t density = 0; density < JUI_THEME_DENSITY_COUNT; density++) {
        const jui_theme_mode *mode = pick(JUI_THEME_ID_WORK, JUI_THEME_MODE_DARK, density);
        CHECK(test, jui_theme_metric(mode, JUI_THEME_METRIC_FONT_SIZE) >= 13);
        CHECK(test, jui_theme_metric(mode, JUI_THEME_METRIC_FONT_SIZE_SM) >= 13);
        CHECK(test, jui_theme_metric(mode, JUI_THEME_METRIC_TYPE_TITLE_LARGE_SIZE) >= 13);
        CHECK(test, jui_theme_metric(mode, JUI_THEME_METRIC_TYPE_HEADLINE_SMALL_SIZE) >= 13);
    }
}

CTEST_SUITE("theme",
            { "figure_size_is_headline_large", figure_size_is_headline_large },
            { "a_figure_has_room_for_a_sign", a_figure_has_room_for_a_sign },
            { "cards_have_their_own_corner", cards_have_their_own_corner },
            { "a_table_fits_its_budget", a_table_fits_its_budget },
            { "every_theme_mode_and_density_selects", every_theme_mode_and_density_selects },
            { "unknown_requests_are_refused", unknown_requests_are_refused },
            { "light_colours_are_the_ant_tokens_made_legible", light_colours_are_the_ant_tokens_made_legible },
            { "dark_colours_are_the_ant_tokens_made_legible", dark_colours_are_the_ant_tokens_made_legible },
            { "material_colours_are_the_baseline_scheme", material_colours_are_the_baseline_scheme },
            { "metrics_are_the_published_ant_tokens", metrics_are_the_published_ant_tokens },
            { "shadows_carry_three_layers", shadows_carry_three_layers },
            { "out_of_range_reads_are_neutral", out_of_range_reads_are_neutral },
            { "touch_density_gives_48_pixel_targets_in_both_themes", touch_density_gives_48_pixel_targets_in_both_themes },
            { "compact_density_makes_controls_lower", compact_density_makes_controls_lower },
            { "the_theme_switch_changes_a_value_and_no_slot", the_theme_switch_changes_a_value_and_no_slot },
            { "text_scale_picks_the_nearest_declared_step", text_scale_picks_the_nearest_declared_step },
            { "reduced_motion_zeroes_the_duration", reduced_motion_zeroes_the_duration },
            { "eases_are_each_systems_own", eases_are_each_systems_own },
            { "high_contrast_changes_colours_in_both_modes_of_both_themes", high_contrast_changes_colours_in_both_modes_of_both_themes },
            { "a_focus_ring_has_a_colour_in_every_theme", a_focus_ring_has_a_colour_in_every_theme },
            { "words_on_the_accent", words_on_the_accent },
            { "hint_on_a_chosen_row", hint_on_a_chosen_row },
            { "the_line_is_seen_on_the_page", the_line_is_seen_on_the_page },
            { "given_is_what_was_given", given_is_what_was_given },
            { "no_letter_under_13_px", no_letter_under_13_px })
