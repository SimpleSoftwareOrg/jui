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
    button_side = 32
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

CTEST_SUITE("reached",
            { "covered_targets", covered_targets })
