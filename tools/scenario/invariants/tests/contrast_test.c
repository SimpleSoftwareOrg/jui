#include <string.h>

#include "ctest/ctest.h"
#include "tools/scenario/invariants/invariants.h"

enum { upper_node = 0, lower_node = 1, node_count = 2, side = 40, raster_side = 100, raster_bytes = 4 };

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

static void a_text_that_cannot_be_judged_is_named(ctest_t *test) {
    fresh();
    text(upper_node, sdk_style_body);
    CHECK_EQ_U64(test, invariants_contrast_plan(&checks, &engine), 1);
    CHECK_EQ_U64(test, invariants_contrast_missed(&checks, &engine), 1);
    CHECK(test, strcmp(checks.found[0].rule, "contrast_unchecked") == 0);
    CHECK_EQ_U64(test, checks.looks.planned, 0);
}

CTEST_SUITE("contrast",
            { "a_text_outside_the_band_waits", a_text_outside_the_band_waits },
            { "a_text_that_cannot_be_judged_is_named", a_text_that_cannot_be_judged_is_named })
