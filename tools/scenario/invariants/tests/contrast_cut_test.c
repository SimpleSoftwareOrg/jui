#include <string.h>

#include "ctest/ctest.h"
#include "tools/looks/contrast.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    list_node = 0,
    text_node = 1,
    node_count = 2,
    raster_side = 100,
    raster_bytes = 4,
    text_side = 40,
    text_top = 20,
    edge = 36,
    ink_row = 28,
    ink_columns = 4,
    full = 255
};

static const double faint_step = 60.0;
static uint8_t pixels[raster_side * raster_side * raster_bytes];
static JuiEngine engine;
static Invariants checks;

static void list_with_text(uint32_t top) {
    jui_engine_init(&engine);
    invariants_start(&checks, 0);
    JuiFrame *frame = &engine.frame;
    frame->nodes = node_count;
    engine.viewport = sdk_size(raster_side, raster_side);
    for (uint32_t node = 0; node < node_count; node++) {
        frame->row[node] = jui_row_none;
        frame->item[node] = jui_row_none;
        frame->parent[node] = node == list_node ? jui_row_none : list_node;
    }
    frame->size[list_node] = sdk_size(raster_side, edge);
    frame->scrolls[0] = (JuiScroll){.node = list_node, .rect = {0, sdk_size(raster_side, edge)}, .axis = sdk_axis_vertical};
    frame->scroll_count = 1;
    frame->editor_node = jui_row_none;
    frame->point[text_node] = sdk_point(0, top);
    frame->size[text_node] = sdk_size(text_side, text_side);
    frame->draws[0] = (JuiDraw){.kind = jui_draw_text, .node = text_node, .point = sdk_point(0, top)};
    frame->draws[0].size = frame->size[text_node];
    frame->draws[0].style = sdk_style_body;
    frame->draws[0].text_length = 1;
    frame->draw_count = 1;
}

static void put(uint32_t column, uint32_t row, LooksShade shade) {
    uint8_t *pixel = pixels + ((size_t)row * raster_side + column) * raster_bytes;
    pixel[0] = (uint8_t)shade.red;
    pixel[1] = (uint8_t)shade.green;
    pixel[2] = (uint8_t)shade.blue;
    pixel[raster_bytes - 1] = full;
}

static void paint(LooksShade inside, LooksShade below) {
    LooksShade ink = looks_over(looks_ink(sdk_style_body), inside);
    for (uint32_t row = 0; row < raster_side; row++) {
        for (uint32_t column = 0; column < raster_side; column++) {
            bool inked = row == ink_row && column < ink_columns;
            put(column, row, inked ? ink : (row < edge ? inside : below));
        }
    }
}

static uint32_t findings(void) {
    InvariantRaster raster = {.pixels = pixels, .width = raster_side, .height = raster_side, .pixel_bytes = raster_bytes, .scale = jui_scale_unit,
                              .rows = raster_side};
    return invariants_contrast_plan(&checks, &engine) == 0 ? checks.found_count : invariants_contrast(&checks, &engine, &raster);
}

static LooksShade white(void) {
    LooksShade shade = {full, full, full};
    return shade;
}

static LooksShade faint(void) {
    LooksShade ink = looks_over(looks_ink(sdk_style_body), white());
    LooksShade shade = {ink.red + faint_step, ink.green + faint_step, ink.blue + faint_step};
    return shade;
}

static void a_faint_text_cut_in_half_is_found(ctest_t *test) {
    list_with_text(text_top);
    paint(faint(), white());
    CHECK_EQ_U64(test, findings(), 1);
    CHECK(test, strcmp(checks.found[0].rule, "text_contrast") == 0);
}

static void the_ground_below_the_edge_does_not_count(ctest_t *test) {
    list_with_text(text_top);
    paint(white(), faint());
    CHECK_EQ_U64(test, findings(), 0);
}

static void a_text_cut_away_does_not_clear_its_look(ctest_t *test) {
    list_with_text(edge);
    paint(faint(), white());
    CHECK_EQ_U64(test, findings(), 0);
    engine.frame.point[text_node] = sdk_point(0, text_top);
    engine.frame.draws[0].point = sdk_point(0, text_top);
    CHECK_EQ_U64(test, findings(), 1);
}

CTEST_SUITE("contrast_cut",
            { "a_faint_text_cut_in_half_is_found", a_faint_text_cut_in_half_is_found },
            { "the_ground_below_the_edge_does_not_count", the_ground_below_the_edge_does_not_count },
            { "a_text_cut_away_does_not_clear_its_look", a_text_cut_away_does_not_clear_its_look })
