#include <string.h>

#include "core/frame/scroll.h"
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

static JuiDraw *cut_text(uint32_t clip_side) {
    fresh();
    JuiFrame *frame = &engine.frame;
    (void)drawn(jui_draw_rect, sdk_box_card, sdk_size(side, side));
    JuiDraw *text = drawn(jui_draw_text, sdk_style_body, sdk_size(view_side, side));
    frame->clips[0] = (JuiRect){frame->point[first_node], sdk_size(clip_side, side)};
    frame->clip_count = 1;
    frame->inner[first_node] = 1;
    return text;
}

static void texts_cut_by_their_own_clip(ctest_t *test) {
    cut_text(side)->clip = 1;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    cut_text(side + aside)->clip = 1;
    CHECK(test, broke("text_inside_card", aside));
    cut_text(side)->clip = 0;
    CHECK(test, broke("text_inside_card", view_side - side));
    JuiDraw *text = cut_text(side);
    text->clip = 1;
    engine.frame.clip[first_node] = 1;
    CHECK(test, broke("text_inside_card", view_side - side));
}

static void own_text_under_a_resting_bar(ctest_t *test) {
    uint32_t room = side;
    for (uint32_t bar = 0; bar <= 1; bar++) {
        (void)cut_text(room);
        engine.preferences_record.scroll = records_scroll_desktop;
        room = side - jui_scroll_bar_room(&engine);
        JuiFrame *frame = &engine.frame;
        frame->row[first_node] = 0;
        frame->clip[first_node] = 0;
        frame->draws[1].clip = frame->inner[first_node];
        JuiRect box = {frame->point[first_node], sdk_size(side, side)};
        frame->scrolls[frame->scroll_count++] = (JuiScroll){.node = first_node, .rect = box, .content = view_side, .axis = sdk_axis_vertical};
        CHECK(test, bar == 1 ? invariants_frame(&checks, &engine) == 0 : broke("under_scroll_bar", side - room));
    }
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
            { "texts_cut_by_their_own_clip", texts_cut_by_their_own_clip },
            { "own_text_under_a_resting_bar", own_text_under_a_resting_bar },
            { "lines_inside_their_component", lines_inside_their_component },
            { "the_line_below_the_page_ends_in_the_window", the_line_below_the_page_ends_in_the_window })
