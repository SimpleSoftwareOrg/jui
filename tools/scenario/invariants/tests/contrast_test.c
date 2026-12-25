#include <string.h>

#include "core/frame/motion.h"
#include "core/host/host.h"
#include "ctest/ctest.h"
#include "theme/theme_axes.h"
#include "tools/looks/contrast.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    upper_node = 0,
    lower_node = 1,
    node_count = 2,
    side = 40,
    edge = 60,
    ink_columns = 20,
    raster_side = 100,
    raster_bytes = 4,
    ant_light_primary = 0x1677ff,
    ant_light_hover = 0x4096ff,
    ant_dark_hover = 0x3c89e8,
    ant_light_layout = 0xf5f5f5,
    ant_dark_container = 0x141414,
    ant_dark_hover_fill = 0x262626,
    ant_wrong_hover_fill = 0x3a3a3a,
    planted_blue = 0x5599ff,
    channel_shift_red = 16,
    channel_shift_green = 8,
    channel_mask = 255
};

static const double top_level = 255.0;
static const double near_step = 20.0;

static uint8_t pixels[raster_side * raster_side * raster_bytes];
static JuiEngine engine;
static Invariants checks;

static void fresh(void) {
    jui_engine_init(&engine);
    invariants_start(&checks, 0);
    memset(pixels, UINT8_MAX, sizeof pixels);
    engine.frame.nodes = node_count;
    engine.viewport = sdk_size(raster_side, raster_side);
    for (uint32_t node = 0; node < node_count; node++) {
        engine.frame.row[node] = jui_row_none;
        engine.frame.item[node] = jui_row_none;
        engine.frame.parent[node] = jui_row_none;
        engine.frame.point[node] = sdk_point(0, node * side);
        engine.frame.size[node] = sdk_size(side, side);
    }
    engine.frame.editor_node = jui_row_none;
}

static void text(uint32_t node, uint32_t style) {
    JuiDraw *draw = &engine.frame.draws[engine.frame.draw_count++];
    memset(draw, 0, sizeof *draw);
    draw->kind = jui_draw_text;
    draw->node = node;
    draw->point = engine.frame.point[node];
    draw->size = engine.frame.size[node];
    draw->style = style;
    draw->text_length = 1;
}

static uint8_t level_of(double channel) {
    return (uint8_t)(channel < 0.0 ? 0.0 : (channel > top_level ? top_level : channel + 0.5));
}

static void put(uint32_t column, uint32_t row, LooksShade shade) {
    uint8_t *pixel = pixels + ((size_t)row * raster_side + column) * raster_bytes;
    pixel[0] = level_of(shade.red);
    pixel[1] = level_of(shade.green);
    pixel[2] = level_of(shade.blue);
}

static void paint_faint(uint32_t style) {
    LooksShade white = {top_level, top_level, top_level};
    LooksShade ink = looks_over(looks_ink(style), white);
    double step = ink.red < top_level / 2.0 ? near_step : -near_step;
    LooksShade ground = {ink.red + step, ink.green + step, ink.blue + step};
    LooksShade letters = looks_over(looks_ink(style), ground);
    for (uint32_t index = 0; index < side * raster_side; index++) {
        put(index % raster_side, side + index / raster_side, ground);
    }
    for (uint32_t column = 0; column < ink_columns; column++) {
        put(column, edge, letters);
    }
}

static void a_text_outside_the_band_waits(ctest_t *test) {
    InvariantRaster above = {pixels, raster_side, raster_side, raster_bytes, jui_scale_unit, 0, side};
    InvariantRaster below = {pixels + (size_t)side * raster_side * raster_bytes, raster_side, raster_side, raster_bytes, jui_scale_unit, side,
                             raster_side - side};
    fresh();
    text(upper_node, sdk_style_body);
    text(lower_node, sdk_style_caption);
    CHECK_EQ_U64(test, invariants_contrast_plan(&checks, &engine), 2);
    CHECK_EQ_U64(test, checks.looks.top, 0);
    (void)invariants_contrast(&checks, &engine, &above);
    CHECK_EQ_U64(test, checks.looks.planned, 1);
    CHECK_EQ_U64(test, checks.looks.top, side);
    (void)invariants_contrast(&checks, &engine, &below);
    CHECK_EQ_U64(test, checks.looks.planned, 0);
}

static void a_text_across_the_edge_is_judged_by_the_next_band(ctest_t *test) {
    InvariantRaster above = {pixels, raster_side, raster_side, raster_bytes, jui_scale_unit, 0, edge};
    InvariantRaster below = {pixels + (size_t)side * raster_side * raster_bytes, raster_side, raster_side, raster_bytes, jui_scale_unit, side, side};
    fresh();
    text(lower_node, sdk_style_caption);
    paint_faint(sdk_style_caption);
    CHECK_EQ_U64(test, invariants_contrast_plan(&checks, &engine), 1);
    CHECK_EQ_U64(test, invariants_contrast(&checks, &engine, &above), 0);
    CHECK_EQ_U64(test, checks.looks.planned, 1);
    CHECK_EQ_U64(test, checks.looks.top, side);
    CHECK_EQ_U64(test, invariants_contrast(&checks, &engine, &below), 1);
    CHECK(test, strcmp(checks.found[0].rule, "text_contrast") == 0);
    CHECK_EQ_U64(test, checks.looks.planned, 0);
}

static void paint_lower(uint32_t style, uint32_t rgb) {
    LooksShade ground = {(double)(rgb >> channel_shift_red & channel_mask), (double)(rgb >> channel_shift_green & channel_mask),
                         (double)(rgb & channel_mask)};
    LooksShade letters = looks_over(looks_ink(style), ground);
    for (uint32_t index = 0; index < side * raster_side; index++) {
        put(index % raster_side, side + index / raster_side, ground);
    }
    for (uint32_t column = 0; column < ink_columns; column++) {
        put(column, edge, letters);
    }
}

static uint32_t judge_lower(uint32_t style, uint32_t rgb) {
    InvariantRaster below = {pixels + (size_t)side * raster_side * raster_bytes, raster_side, raster_side, raster_bytes, jui_scale_unit, side, side};
    fresh();
    text(lower_node, style);
    paint_lower(style, rgb);
    return invariants_contrast_plan(&checks, &engine) == 0 ? checks.found_count : invariants_contrast(&checks, &engine, &below);
}

static void ant_normal_525_excuses_only_exact_tokens(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, 100));
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK_EQ_U64(test, judge_lower(sdk_style_inverse, ant_light_primary), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_style_inverse, ant_light_hover), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_style_link, ant_light_layout), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_tone_accent << sdk_text_tone_shift, ant_light_layout), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_style_inverse, planted_blue), 1);
    CHECK_EQ_U64(test, judge_lower(sdk_style_link, ant_light_primary), 1);
    CHECK_EQ_U64(test, judge_lower(sdk_tone_accent << sdk_text_tone_shift, ant_light_primary), 1);
    CHECK_EQ_U64(test, judge_lower(sdk_style_caption, ant_light_primary), 1);
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_DARK, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, 100));
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_DARK, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK_EQ_U64(test, judge_lower(sdk_style_inverse, ant_dark_hover), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_style_link, ant_dark_container), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_tone_accent << sdk_text_tone_shift, ant_dark_container), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_style_link, ant_dark_hover_fill), 0);
    CHECK_EQ_U64(test, judge_lower(sdk_style_link, ant_wrong_hover_fill), 1);
    CHECK_EQ_U64(test, judge_lower(sdk_tone_accent << sdk_text_tone_shift, ant_wrong_hover_fill), 1);
    CHECK_EQ_U64(test, judge_lower(sdk_style_inverse, planted_blue), 1);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void high_contrast_and_material_are_not_excused_by_525(ctest_t *test) {
    JuiHostTheme saved = jui_host_theme_state();
    CHECK(test, jui_host_theme(JUI_THEME_ID_ANT, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_HIGH, JUI_THEME_MOTION_FULL, 100));
    CHECK_EQ_U64(test, judge_lower(sdk_style_inverse, ant_light_primary), 1);
    CHECK(test, jui_host_theme(JUI_THEME_ID_MATERIAL, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE));
    CHECK(test, jui_host_preferences(JUI_THEME_MODE_LIGHT, JUI_THEME_CONTRAST_NORMAL, JUI_THEME_MOTION_FULL, 100));
    CHECK_EQ_U64(test, judge_lower(sdk_style_inverse, ant_light_primary), 1);
    CHECK(test, jui_host_theme_restore(&saved));
}

static void a_text_that_cannot_be_judged_is_named(ctest_t *test) {
    fresh();
    text(upper_node, sdk_style_body);
    CHECK_EQ_U64(test, invariants_contrast_plan(&checks, &engine), 1);
    CHECK_EQ_U64(test, invariants_contrast_missed(&checks, &engine), 1);
    CHECK(test, strcmp(checks.found[0].rule, "contrast_unchecked") == 0);
    CHECK_EQ_U64(test, checks.looks.planned, 0);
}

static void box(uint32_t node) {
    JuiDraw *draw = &engine.frame.draws[engine.frame.draw_count++];
    memset(draw, 0, sizeof *draw);
    draw->kind = jui_draw_rect;
    draw->node = node;
    draw->point = engine.frame.point[node];
    draw->size = engine.frame.size[node];
    draw->style = sdk_box_button;
}

static void paint_good_lower(void) {
    LooksShade white = {top_level, top_level, top_level};
    LooksShade letters = looks_over(looks_ink(sdk_style_caption), white);
    for (uint32_t column = 0; column < ink_columns; column++) {
        put(column, edge, letters);
    }
}

static uint32_t check_lower(void) {
    InvariantRaster below = {pixels + (size_t)side * raster_side * raster_bytes, raster_side, raster_side, raster_bytes, jui_scale_unit, side, side};
    return invariants_contrast_plan(&checks, &engine) == 0 ? checks.found_count : invariants_contrast(&checks, &engine, &below);
}

static void effect_progress_rechecks_contrast(ctest_t *test) {
    fresh();
    box(lower_node);
    text(lower_node, sdk_style_caption);
    paint_good_lower();
    engine.frame.ways.effect = (JuiWayEffect){0, sdk_point(0, 0), 16, jui_motion_full, jui_way_effect_ripple};
    CHECK_EQ_U64(test, check_lower(), 0);
    paint_faint(sdk_style_caption);
    engine.frame.ways.effect.progress = 200;
    CHECK_EQ_U64(test, check_lower(), 1);
    CHECK(test, checks.found[0].rule != 0 && strcmp(checks.found[0].rule, "text_contrast") == 0);
}

static void effect_draw_rechecks_contrast(ctest_t *test) {
    fresh();
    box(upper_node);
    box(lower_node);
    text(lower_node, sdk_style_caption);
    paint_good_lower();
    engine.frame.ways.effect = (JuiWayEffect){0, sdk_point(0, 0), 200, jui_motion_full, jui_way_effect_ripple};
    CHECK_EQ_U64(test, check_lower(), 0);
    paint_faint(sdk_style_caption);
    engine.frame.ways.effect.draw = 1;
    CHECK_EQ_U64(test, check_lower(), 1);
    CHECK(test, checks.found[0].rule != 0 && strcmp(checks.found[0].rule, "text_contrast") == 0);
}

static void effect_point_rechecks_contrast(ctest_t *test) {
    fresh();
    box(lower_node);
    text(lower_node, sdk_style_caption);
    paint_good_lower();
    engine.frame.ways.effect = (JuiWayEffect){0, sdk_point(0, 0), 120, jui_motion_full, jui_way_effect_ripple};
    CHECK_EQ_U64(test, check_lower(), 0);
    paint_faint(sdk_style_caption);
    engine.frame.ways.effect.point = sdk_point(side, side);
    CHECK_EQ_U64(test, check_lower(), 1);
    CHECK(test, checks.found[0].rule != 0 && strcmp(checks.found[0].rule, "text_contrast") == 0);
}

CTEST_SUITE("contrast",
            { "a_text_outside_the_band_waits", a_text_outside_the_band_waits },
            { "a_text_across_the_edge_is_judged_by_the_next_band", a_text_across_the_edge_is_judged_by_the_next_band },
            { "ant_normal_525_excuses_only_exact_tokens", ant_normal_525_excuses_only_exact_tokens },
            { "high_contrast_and_material_are_not_excused_by_525", high_contrast_and_material_are_not_excused_by_525 },
            { "a_text_that_cannot_be_judged_is_named", a_text_that_cannot_be_judged_is_named },
            { "effect_progress_rechecks_contrast", effect_progress_rechecks_contrast },
            { "effect_draw_rechecks_contrast", effect_draw_rechecks_contrast },
            { "effect_point_rechecks_contrast", effect_point_rechecks_contrast })
