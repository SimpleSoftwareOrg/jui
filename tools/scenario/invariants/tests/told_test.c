#include <string.h>

#include "ctest/ctest.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    list_node = 0,
    first_node = 1,
    node_count = 3,
    side = 40,
    view_side = 100
};

static JuiEngine engine;
static Invariants checks;

static void entry(uint32_t node, uint32_t role, uint32_t flags) {
    JuiFrame *frame = &engine.frame;
    JuiA11y *added = &frame->a11y[frame->a11y_count++];
    memset(added, 0, sizeof *added);
    added->node = node;
    added->role = role;
    added->flags = flags;
    added->text_offset = frame->text_used;
    added->text_length = node == list_node ? 0 : 3;
    memcpy(frame->text + frame->text_used, "Pay", added->text_length);
    frame->text_used += added->text_length;
}

static void number_drawn(char digit) {
    JuiFrame *frame = &engine.frame;
    JuiDraw *draw = &frame->draws[frame->draw_count++];
    memset(draw, 0, sizeof *draw);
    draw->kind = jui_draw_text;
    draw->node = list_node;
    draw->size = sdk_size(side, side);
    draw->style = sdk_style_body;
    draw->text_offset = frame->text_used;
    draw->text_length = 1;
    frame->text[frame->text_used++] = (uint8_t)digit;
}

static void list_of_two(uint32_t flags, uint32_t role) {
    jui_engine_init(&engine);
    invariants_start(&checks, 0);
    JuiFrame *frame = &engine.frame;
    frame->nodes = node_count;
    frame->first[list_node] = first_node;
    frame->count[list_node] = node_count - 1;
    engine.viewport = sdk_size(view_side, view_side);
    for (uint32_t node = 0; node < node_count; node++) {
        frame->row[node] = jui_row_none;
        frame->item[node] = jui_row_none;
        frame->parent[node] = node == list_node ? jui_row_none : list_node;
        frame->size[node] = sdk_size(side, side);
    }
    frame->editor_node = jui_row_none;
    entry(list_node, sdk_role_list, flags);
    entry(first_node, sdk_role_text, 0);
    entry(first_node + 1, role, 0);
}

static bool untold(void) {
    uint32_t found = invariants_frame(&checks, &engine);
    for (uint32_t i = 0; i < found; i++) {
        if (strcmp(checks.found[i].rule, "told") == 0) {
            return true;
        }
    }
    return false;
}

static void the_number_of_a_step_is_its_place(ctest_t *test) {
    list_of_two(sdk_a11y_positioned, sdk_role_text);
    number_drawn('2');
    CHECK(test, !untold());
}

static void a_number_without_a_place_is_found(ctest_t *test) {
    list_of_two(0, sdk_role_text);
    number_drawn('2');
    CHECK(test, untold());
    list_of_two(sdk_a11y_positioned, sdk_role_button);
    number_drawn('2');
    CHECK(test, untold());
    list_of_two(sdk_a11y_positioned, sdk_role_text);
    number_drawn('3');
    CHECK(test, untold());
    list_of_two(sdk_a11y_positioned, sdk_role_text);
    number_drawn('x');
    CHECK(test, untold());
}

CTEST_SUITE("told",
            { "the_number_of_a_step_is_its_place", the_number_of_a_step_is_its_place },
            { "a_number_without_a_place_is_found", a_number_without_a_place_is_found })
