#include <string.h>

#include "core/host/host.h"
#include "ctest/ctest.h"
#include "theme/theme_axes.h"
#include "tools/scenario/invariants/invariants.h"

enum { root_node = 0, own_node = 1, node_count = 2, side = 40, view_side = 100, lead = 4, square_radio = 2, round_check = 3 };

static JuiEngine engine;
static Invariants checks;

static void fresh(uint32_t theme) {
    (void)jui_host_theme(theme, JUI_THEME_MODE_LIGHT, JUI_THEME_DENSITY_COMFORTABLE);
    jui_engine_init(&engine);
    invariants_start(&checks, 0);
    JuiFrame *frame = &engine.frame;
    frame->nodes = node_count;
    engine.viewport = sdk_size(view_side, view_side);
    for (uint32_t node = 0; node < node_count; node++) {
        frame->row[node] = jui_row_none;
        frame->item[node] = jui_row_none;
        frame->parent[node] = node == root_node ? jui_row_none : root_node;
        frame->size[node] = sdk_size(side, side);
    }
    frame->editor_node = jui_row_none;
}

static void draw_mark(uint32_t box) {
    uint32_t mark = jui_host_token(box == sdk_box_radio_on || box == sdk_box_radio_off ? sdk_token_radio_size : sdk_token_check_size);
    JuiDraw *draw = &engine.frame.draws[engine.frame.draw_count++];
    *draw = (JuiDraw){.kind = jui_draw_rect, .point = sdk_point(lead, lead), .size = sdk_size(mark, mark), .style = box, .node = own_node};
}

static uint32_t entry_said(uint32_t role, uint32_t box) {
    engine.frame.a11y[engine.frame.a11y_count++] = (JuiA11y){.node = own_node, .role = role, .flags = sdk_a11y_has_checked, .text_length = 1};
    draw_mark(box);
    bool found = invariants_frame(&checks, &engine) > 0 && strcmp(checks.found[0].rule, "paint_semantics") == 0;
    return found ? checks.found[0].detail : 0;
}

static uint32_t row_said(uint8_t role, uint32_t box) {
    JuiA11yRows *rows = &engine.frame.a11y_rows;
    rows->rows[rows->count++] = (JuiA11yRow){.row = 1, .size = sdk_size(side, side), .text_length = 1, .node = own_node, .role = role};
    draw_mark(box);
    bool found = invariants_frame(&checks, &engine) > 0 && strcmp(checks.found[0].rule, "paint_semantics") == 0;
    return found ? checks.found[0].detail : 0;
}

static void the_shape_says_one_or_several(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        fresh(theme);
        CHECK_EQ_U64(test, entry_said(sdk_role_radio, sdk_box_radio_on), 0);
        fresh(theme);
        CHECK_EQ_U64(test, entry_said(sdk_role_checkbox, sdk_box_check_mark), 0);
        fresh(theme);
        CHECK_EQ_U64(test, entry_said(sdk_role_radio, sdk_box_check_off), square_radio);
        fresh(theme);
        CHECK_EQ_U64(test, entry_said(sdk_role_checkbox, sdk_box_radio_off), round_check);
    }
}

static void the_rows_a_component_draws_are_judged_too(ctest_t *test) {
    for (uint32_t theme = 0; theme < JUI_THEME_ID_COUNT; theme++) {
        fresh(theme);
        CHECK_EQ_U64(test, row_said(sdk_role_radio, sdk_box_radio_off), 0);
        fresh(theme);
        CHECK_EQ_U64(test, row_said(sdk_role_checkbox, sdk_box_check_mixed), 0);
        fresh(theme);
        CHECK_EQ_U64(test, row_said(sdk_role_radio, sdk_box_check_mark), square_radio);
        fresh(theme);
        CHECK_EQ_U64(test, row_said(sdk_role_checkbox, sdk_box_radio_on), round_check);
    }
}

CTEST_SUITE("marks",
            {"the_shape_says_one_or_several", the_shape_says_one_or_several},
            {"the_rows_a_component_draws_are_judged_too", the_rows_a_component_draws_are_judged_too})
