#include <string.h>

#include "ctest/ctest.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    root_node = 0,
    first_node = 1,
    second_node = 2,
    node_count = 3,
    side = 40,
    view_side = 100,
    button_side = 32,
    pane_shift = 10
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

static void target(uint32_t node, uint32_t across, uint32_t width) {
    JuiTarget *added = &engine.frame.targets[engine.frame.target_count++];
    added->node = node;
    added->rect.point = sdk_point(across, sdk_top(engine.frame.point[node]));
    added->rect.size = sdk_size(width, width);
}

static bool broke(const char *rule) {
    uint32_t found = invariants_frame(&checks, &engine);
    return found > 0 && strcmp(checks.found[0].rule, rule) == 0;
}

static void lifted(uint32_t node, uint32_t layer) {
    JuiOverlay *overlay = &engine.frame.overlays[engine.frame.overlay_count++];
    memset(overlay, 0, sizeof *overlay);
    overlay->node = node;
    overlay->caller = node;
    overlay->layer = layer;
}

static void two_at_one_place(uint32_t under, uint32_t over) {
    fresh();
    engine.frame.point[second_node] = engine.frame.point[first_node];
    target(first_node, 0, button_side);
    target(second_node, 0, button_side);
    if (under != 0) {
        lifted(first_node, under);
    }
    if (over != 0) {
        lifted(second_node, over);
    }
}

static void covered_targets(ctest_t *test) {
    two_at_one_place(0, 0);
    CHECK(test, broke("target_reached"));
    two_at_one_place(sdk_overlay_anchored, sdk_overlay_toast);
    CHECK(test, broke("target_reached"));
    two_at_one_place(sdk_overlay_modal, sdk_overlay_toast);
    CHECK(test, broke("target_reached"));
    two_at_one_place(0, sdk_overlay_toast);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    two_at_one_place(sdk_overlay_toast, sdk_overlay_anchored);
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
    two_at_one_place(0, 0);
    engine.frame.parent[second_node] = first_node;
    CHECK_EQ_U64(test, invariants_frame(&checks, &engine), 0);
}

static uint32_t found(const char *rule) {
    uint32_t detail = 0;
    uint32_t count = invariants_frame(&checks, &engine);
    for (uint32_t i = 0; i < count; i++) {
        detail = strcmp(checks.found[i].rule, rule) == 0 ? checks.found[i].detail : detail;
    }
    return detail;
}

static void panel_below_the_caller(uint32_t drawn_by, uint32_t gap) {
    fresh();
    lifted(second_node, sdk_overlay_anchored);
    JuiFrame *frame = &engine.frame;
    JuiOverlay *overlay = &frame->overlays[0];
    frame->point[second_node] = sdk_point(0, side + side + gap);
    overlay->caller = first_node;
    overlay->boxed = 1;
    overlay->box_style = sdk_box_popup;
    overlay->box = (JuiRect){frame->point[second_node], sdk_size(side, 1)};
    frame->draws[0] = (JuiDraw){.kind = jui_draw_rect, .point = overlay->box.point, .size = overlay->box.size, .style = sdk_box_popup, .node = drawn_by};
    frame->draw_count = 1;
}

static void pulled(int32_t over) {
    engine.frame.scrolls[0] = (JuiScroll){.node = root_node, .axis = sdk_axis_vertical, .over = over};
    engine.frame.scroll_count = 1;
}

static void a_panel_moves_with_what_lies_on_it(ctest_t *test) {
    panel_below_the_caller(first_node, 0);
    CHECK_EQ_U64(test, found("overlay_parted"), 0);
    pulled(-3);
    CHECK_EQ_U64(test, found("overlay_parted"), 3);
    panel_below_the_caller(second_node, 0);
    pulled(-3);
    CHECK_EQ_U64(test, found("overlay_parted"), 0);
    panel_below_the_caller(jui_row_none, 0);
    engine.frame.scrolls[0] = (JuiScroll){.node = second_node, .axis = sdk_axis_vertical, .remainder = pane_shift, .whole = 1};
    engine.frame.scroll_count = 1;
    CHECK_EQ_U64(test, found("overlay_parted"), 0);
}

static void an_overlay_stands_beside_its_caller(ctest_t *test) {
    uint32_t gap = sdk_token(sdk_token_gap);
    panel_below_the_caller(second_node, gap);
    CHECK_EQ_U64(test, found("overlay_astray"), 0);
    panel_below_the_caller(second_node, gap + 1);
    CHECK_EQ_U64(test, found("overlay_astray"), side + side + gap + 1);
    panel_below_the_caller(second_node, gap);
    pulled(1);
    CHECK_EQ_U64(test, found("overlay_astray"), side + side + gap);
}

CTEST_SUITE("reached",
            { "covered_targets", covered_targets },
            { "a_panel_moves_with_what_lies_on_it", a_panel_moves_with_what_lies_on_it },
            { "an_overlay_stands_beside_its_caller", an_overlay_stands_beside_its_caller })
