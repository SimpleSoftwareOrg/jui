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

static bool tells(const char *told, const char *words) {
    list_of_two(0, sdk_role_text);
    engine.frame.a11y[0].text_offset = engine.frame.text_used;
    engine.frame.a11y[0].text_length = (uint32_t)strlen(told);
    memcpy(engine.frame.text + engine.frame.text_used, told, strlen(told));
    engine.frame.text_used += (uint32_t)strlen(told);
    number_drawn(words[0]);
    uint32_t more = (uint32_t)strlen(words) - 1;
    memcpy(engine.frame.text + engine.frame.text_used, words + 1, more);
    engine.frame.text_used += more;
    engine.frame.draws[engine.frame.draw_count - 1].text_length += more;
    return !untold();
}

static void a_short_figure_is_told_by_the_whole_one(ctest_t *test) {
    CHECK(test, tells("Revenue 12345.67", "12.3k"));
    CHECK(test, tells("Revenue 12345.67 +12.5%", "12k"));
    CHECK(test, tells("Loss -128400 -112.3%", "-128k"));
    CHECK(test, tells("Loss -128400 -112.3%", "-112%"));
    CHECK(test, tells("Most 9007199254740991", "9007T"));
    CHECK(test, tells("Share 42.10%", "42%"));
}

static void another_figure_is_not_told_by_it(ctest_t *test) {
    CHECK(test, !tells("Revenue 12345.67", "12.4k"));
    CHECK(test, !tells("Revenue 12345.67", "12.3M"));
    CHECK(test, !tells("Revenue 12345.67", "2.3k"));
    CHECK(test, !tells("Revenue 12345.67", "-12.3k"));
    CHECK(test, !tells("Share 42.10", "42%"));
    CHECK(test, !tells("Share 42.10", "42.10%"));
    CHECK(test, !tells("Price 3.50", "4"));
    CHECK(test, !tells("Pay 12000", "k"));
}

CTEST_SUITE("told",
            { "a_short_figure_is_told_by_the_whole_one", a_short_figure_is_told_by_the_whole_one },
            { "another_figure_is_not_told_by_it", another_figure_is_not_told_by_it },
            { "the_number_of_a_step_is_its_place", the_number_of_a_step_is_its_place },
            { "a_number_without_a_place_is_found", a_number_without_a_place_is_found })
