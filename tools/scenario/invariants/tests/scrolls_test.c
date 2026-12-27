#include <string.h>

#include "core/frame/panels.h"
#include "ctest/ctest.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    root_node = 0,
    first_node = 1,
    second_node = 2,
    third_node = 3,
    node_count = 4,
    side = 40,
    row_top = 60,
    view_side = 100,
    far_down = 300,
    control_side = 32,
    pane_shift = 10
};

static JuiEngine engine;
static Invariants checks;

static void fresh(uint32_t options) {
    jui_engine_init(&engine);
    invariants_start(&checks, options);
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

static bool broke(const char *rule) {
    return invariants_frame(&checks, &engine) == 1 && strcmp(checks.found[0].rule, rule) == 0;
}

static void scrolls_one_in_the_other(uint32_t inner) {
    fresh(0);
    JuiFrame *frame = &engine.frame;
    frame->parent[second_node] = first_node;
    frame->first[root_node] = first_node;
    frame->count[root_node] = 1;
    frame->first[first_node] = second_node;
    frame->count[first_node] = 1;
    frame->point[second_node] = frame->point[first_node];
    frame->scrolls[0] = (JuiScroll){.node = first_node, .axis = sdk_axis_vertical, .rect = {frame->point[first_node], sdk_size(side, side)}};
    frame->scrolls[1] = (JuiScroll){.node = second_node, .axis = sdk_axis_vertical, .rect = {frame->point[second_node], sdk_size(side, inner)}};
    frame->scroll_count = 2;
}

static void a_scroll_is_not_longer_than_the_one_around_it(ctest_t *test) {
    scrolls_one_in_the_other(side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    scrolls_one_in_the_other(far_down);
    CHECK(test, broke("scroll_inside"));
    CHECK_EQ_U64(test, checks.found[0].detail, far_down - side);
    scrolls_one_in_the_other(far_down);
    engine.frame.scrolls[1].axis = sdk_axis_horizontal;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void a_scroll_of_three_controls_may_be_longer(ctest_t *test) {
    scrolls_one_in_the_other(control_side * jui_weight_floor);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    scrolls_one_in_the_other(control_side * jui_weight_floor + 1);
    CHECK(test, broke("scroll_inside"));
}

static void text_at(uint32_t node, uint32_t top) {
    engine.frame.draws[engine.frame.draw_count++] =
        (JuiDraw){.kind = jui_draw_text, .node = node, .point = sdk_point(0, top), .size = sdk_size(side, side), .style = sdk_style_body, .text_length = 1};
}

static void row_of_a_scroll_beside_a_text(uint32_t height) {
    fresh(0);
    JuiFrame *frame = &engine.frame;
    frame->parent[second_node] = first_node;
    frame->parent[third_node] = second_node;
    frame->point[second_node] = frame->point[first_node];
    frame->scrolls[0] = (JuiScroll){.node = second_node, .axis = sdk_axis_vertical, .rect = {frame->point[second_node], sdk_size(side, height)}};
    frame->scroll_count = 1;
    text_at(first_node, sdk_top(frame->point[first_node]) + side);
    text_at(third_node, sdk_top(frame->point[first_node]) + row_top);
}

static void a_text_scrolled_out_of_view_lies_on_nothing(ctest_t *test) {
    row_of_a_scroll_beside_a_text(side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    row_of_a_scroll_beside_a_text(row_top);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    row_of_a_scroll_beside_a_text(row_top + 1);
    CHECK(test, broke("text_overlap"));
}

static void scroll_above_a_sibling(uint32_t height) {
    fresh(0);
    JuiFrame *frame = &engine.frame;
    frame->first[root_node] = first_node;
    frame->count[root_node] = node_count - 1;
    frame->scrolls[0] = (JuiScroll){.node = first_node, .axis = sdk_axis_vertical, .rect = {frame->point[first_node], sdk_size(side, height)}};
    frame->scroll_count = 1;
}

static void a_scroll_ends_above_a_later_sibling(ctest_t *test) {
    scroll_above_a_sibling(side);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    scroll_above_a_sibling(side + 1);
    CHECK(test, broke("scroll_inside"));
    CHECK_EQ_U64(test, checks.found[0].detail, 0);
    scroll_above_a_sibling(side + 1);
    engine.frame.size[second_node] = 0;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static uint32_t laid_out(uint32_t times) {
    invariants_before_frame(&checks, &engine);
    engine.builds += times;
    return invariants_frame(&checks, &engine);
}

static void a_frame_is_laid_out_at_most_twice(ctest_t *test) {
    fresh(0);
    CHECK_EQ_U64(test, laid_out(2), 0);
    engine.builds += 4;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    CHECK_EQ_U64(test, laid_out(4), 0);
    CHECK_EQ_U64(test, laid_out(2), 0);
    CHECK_EQ_U64(test, laid_out(3), 0);
    CHECK_EQ_U64(test, laid_out(3), 1);
    CHECK(test, strcmp(checks.found[0].rule, "layouts_per_frame") == 0);
}

static void a_key_that_moves_the_focus_may_jump_again(ctest_t *test) {
    fresh(0);
    CHECK_EQ_U64(test, laid_out(3), 0);
    checks.focus_moved = true;
    CHECK_EQ_U64(test, laid_out(3), 0);
    checks.focus_moved = true;
    CHECK_EQ_U64(test, laid_out(3), 1);
    CHECK(test, strcmp(checks.found[0].rule, "layouts_per_frame") == 0);
}

static void no_frame_is_laid_out_five_times(ctest_t *test) {
    fresh(0);
    CHECK_EQ_U64(test, laid_out(5), 1);
    CHECK(test, strcmp(checks.found[0].rule, "layouts_per_frame") == 0);
}

static void entry_in_a_scroll(uint32_t top, uint32_t scale) {
    fresh(0);
    JuiFrame *frame = &engine.frame;
    engine.scale = scale;
    frame->row[first_node] = first_node;
    frame->row[second_node] = second_node;
    frame->parent[second_node] = first_node;
    frame->point[second_node] = sdk_point(0, top);
    frame->scrolls[0] = (JuiScroll){.node = first_node, .axis = sdk_axis_vertical, .rect = {frame->point[first_node], sdk_size(side, side)}};
    frame->scroll_count = 1;
    frame->clips[0] = frame->scrolls[0].rect;
    frame->clip_count = 1;
    frame->inner[first_node] = 1;
    frame->clip[second_node] = 1;
    frame->inner[second_node] = 1;
    frame->a11y[0] = (JuiA11y){.node = second_node, .role = sdk_role_group};
    frame->a11y_count = 1;
}

static void a_box_ends_with_what_is_seen(ctest_t *test) {
    static const uint32_t tops[] = {side, side + side / 2, far_down};
    for (uint32_t i = 0; i < sizeof tops / sizeof tops[0]; i++) {
        entry_in_a_scroll(tops[i], 0);
        CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
        entry_in_a_scroll(tops[i], jui_scale_unit * 2);
        CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    }
    entry_in_a_scroll(side + side / 2, jui_scale_unit * 2);
    engine.frame.clip[second_node] = 0;
    CHECK(test, broke("box_in_view"));
    CHECK_EQ_U64(test, checks.found[0].detail, side);
    entry_in_a_scroll(side, 0);
    engine.frame.clips[0].size = 0;
    CHECK(test, broke("box_in_view"));
    CHECK_EQ_U64(test, checks.found[0].detail, 0);
}

static void a_row_of_a_whole_scroll_ends_with_it(ctest_t *test) {
    fresh(0);
    JuiFrame *frame = &engine.frame;
    frame->row[first_node] = first_node;
    frame->scrolls[0] = (JuiScroll){.node = first_node, .axis = sdk_axis_vertical, .rect = {sdk_point(0, 0), sdk_size(side, side)}, .whole = 1};
    frame->scroll_count = 1;
    frame->clips[0] = frame->scrolls[0].rect;
    frame->clip_count = 1;
    frame->clip[first_node] = 1;
    frame->inner[first_node] = 1;
    frame->overlays[0] = (JuiOverlay){.node = first_node, .caller = first_node, .layer = sdk_overlay_anchored};
    frame->overlay_count = 1;
    frame->a11y[0] = (JuiA11y){.node = first_node, .role = sdk_role_combobox};
    frame->a11y_count = 1;
    frame->a11y_rows.rows[0] = (JuiA11yRow){.node = first_node, .row = 1, .role = sdk_role_option, .point = sdk_point(0, side + 1), .size = sdk_size(side, side)};
    frame->a11y_rows.count = 1;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static void a_scrolled_leaf_pane_moves_its_rows(ctest_t *test) {
    fresh(0);
    JuiFrame *frame = &engine.frame;
    frame->row[first_node] = first_node;
    jui_frame_mark_pane(frame, first_node);
    frame->scrolls[0] = (JuiScroll){.node = first_node, .axis = sdk_axis_vertical, .rect = {sdk_point(0, 0), sdk_size(side, side)}, .remainder = pane_shift, .whole = 1};
    frame->scroll_count = 1;
    frame->clips[0] = frame->scrolls[0].rect;
    frame->clip_count = 1;
    frame->clip[first_node] = 1;
    frame->inner[first_node] = 1;
    frame->overlays[0] = (JuiOverlay){.node = first_node, .caller = first_node, .layer = sdk_overlay_anchored};
    frame->overlay_count = 1;
    frame->a11y[0] = (JuiA11y){.node = first_node, .role = sdk_role_combobox};
    frame->a11y_count = 1;
    frame->a11y_rows.rows[0] = (JuiA11yRow){.node = first_node, .row = 1, .role = sdk_role_option, .point = sdk_point(0, side / 2), .size = sdk_size(side, side)};
    frame->a11y_rows.count = 1;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

CTEST_SUITE("scrolls",
            { "a_text_scrolled_out_of_view_lies_on_nothing", a_text_scrolled_out_of_view_lies_on_nothing },
            { "a_box_ends_with_what_is_seen", a_box_ends_with_what_is_seen },
            { "a_row_of_a_whole_scroll_ends_with_it", a_row_of_a_whole_scroll_ends_with_it },
            { "a_scrolled_leaf_pane_moves_its_rows", a_scrolled_leaf_pane_moves_its_rows },
            { "a_frame_is_laid_out_at_most_twice", a_frame_is_laid_out_at_most_twice },
            { "a_key_that_moves_the_focus_may_jump_again", a_key_that_moves_the_focus_may_jump_again },
            { "no_frame_is_laid_out_five_times", no_frame_is_laid_out_five_times },
            { "a_scroll_is_not_longer_than_the_one_around_it", a_scroll_is_not_longer_than_the_one_around_it },
            { "a_scroll_of_three_controls_may_be_longer", a_scroll_of_three_controls_may_be_longer },
            { "a_scroll_ends_above_a_later_sibling", a_scroll_ends_above_a_later_sibling })
