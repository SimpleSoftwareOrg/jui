#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    root_node = 0,
    first_node = 1,
    node_count = 2,
    side = 40,
    view_side = 100,
    aside = 16
};

static JuiEngine engine;
static Invariants checks;

static void fresh(void) {
    jui_engine_init(&engine);
    invariants_start(&checks, 0);
    JuiFrame *frame = &engine.frame;
    frame->nodes = node_count;
    engine.viewport = sdk_size(view_side, view_side);
    for (uint32_t node = 0; node < node_count; node++) {
        frame->row[node] = jui_row_none;
        frame->item[node] = jui_row_none;
        frame->parent[node] = node == root_node ? jui_row_none : root_node;
        frame->point[node] = sdk_point(0, node * side);
        frame->size[node] = sdk_size(side, side);
    }
    frame->editor_node = jui_row_none;
}

static JuiDraw *drawn(uint32_t kind, uint32_t style, SdkSize size) {
    JuiDraw *draw = &engine.frame.draws[engine.frame.draw_count++];
    memset(draw, 0, sizeof *draw);
    draw->kind = kind;
    draw->style = style;
    draw->node = first_node;
    draw->point = engine.frame.point[first_node];
    draw->size = size;
    draw->text_length = kind == jui_draw_text ? 1 : 0;
    return draw;
}

static bool broke(const char *rule, uint32_t detail) {
    uint32_t found = invariants_frame(&checks, &engine);
    return found > 0 && strcmp(checks.found[0].rule, rule) == 0 && checks.found[0].detail == detail;
}

static void texts_inside_their_card(ctest_t *test) {
    fresh();
    (void)drawn(jui_draw_rect, sdk_box_card, sdk_size(side, side));
    JuiDraw *text = drawn(jui_draw_text, sdk_style_body, sdk_size(side, side));
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    invariants_start(&checks, 0);
    text->point = sdk_point(aside, sdk_top(engine.frame.point[first_node]));
    CHECK(test, broke("text_inside_card", aside));
    fresh();
    drawn(jui_draw_text, sdk_style_body, sdk_size(side, side))->point = sdk_point(aside, 0);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void lines_inside_their_component(ctest_t *test) {
    uint32_t line = jui_host_token(sdk_token_line_height_body);
    uint32_t lines = line + line;
    fresh();
    engine.frame.size[first_node] = sdk_size(side, lines);
    (void)drawn(jui_draw_text, sdk_style_body, sdk_size(side, lines));
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    fresh();
    engine.frame.size[first_node] = sdk_size(side, line);
    (void)drawn(jui_draw_text, sdk_style_body, sdk_size(side, lines));
    CHECK(test, broke("lines_inside", line));
    fresh();
    engine.frame.size[first_node] = sdk_size(side, 1);
    (void)drawn(jui_draw_text, sdk_style_body, sdk_size(side, line));
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void the_line_below_the_page_ends_in_the_window(ctest_t *test) {
    uint32_t line = jui_host_token(sdk_token_line_height_caption);
    uint32_t lines = line + line;
    for (uint32_t gone = 0; gone <= 1; gone++) {
        fresh();
        engine.notice_height = lines;
        JuiDraw *text = drawn(jui_draw_text, sdk_style_caption, sdk_size(side, lines));
        text->point = sdk_point(0, view_side + gone);
        engine.frame.size[first_node] = sdk_size(side, view_side);
        CHECK(test, gone == 0 ? invariants_frame(&checks, &engine) == 0 : broke("lines_inside", gone));
    }
}

CTEST_SUITE("inside",
            { "texts_inside_their_card", texts_inside_their_card },
            { "lines_inside_their_component", lines_inside_their_component },
            { "the_line_below_the_page_ends_in_the_window", the_line_below_the_page_ends_in_the_window })
