#include "ctest/ctest.h"

#include <string.h>

#include "kit.h"

enum {
    bar = 32,
    tall_bar = 88,
    tall_least = 5 * tall_bar + dock_gap + 2 * tall_bar,
    tall_height = 1000,
    natural = 80,
    phone_width = 320,
    phone_height = 480,
    group_tabs = 8,
    all_tabs = 12
};

static const char twelve[] = "row(500:tabs(a,b,c,d,e,f),500:tabs(g,h,i,j,k,l))";
static DockLayout layout;
static uint32_t state;

static void arrive(const char *text) {
    (void)kit_read(&layout, text, (uint32_t)strlen(text));
    kit_know_letters(&layout);
    state = dock_settle(&layout, state);
    dock_choose(&layout, state);
}

static void begin(const char *text) {
    layout.bar = bar;
    state = 0;
    arrive(text);
}

static void press(uint32_t tab) {
    state = dock_pick(&layout, state, tab);
    dock_choose(&layout, state);
}

static uint32_t open_beside(uint32_t tab) {
    return dock_open_tab(&layout, dock_group_with(&layout, tab));
}

static void the_choice_survives_a_new_text(ctest_t *test) {
    begin("row(500:tabs(a,b*,c),500:tabs(d,e))");
    CHECK_EQ_U64(test, open_beside(0), 1);
    press(2);
    CHECK_EQ_U64(test, open_beside(0), 2);
    arrive("row(500:tabs(a,b*,c),500:tabs(e,d))");
    CHECK_EQ_U64(test, open_beside(0), 2);
    CHECK_EQ_U64(test, open_beside(3), 4);
    arrive("column(500:tabs(e),500:tabs(d,c,b*,a))");
    CHECK_EQ_U64(test, open_beside(0), 2);
}

static void the_mark_counts_where_nobody_has_chosen(ctest_t *test) {
    begin("tabs(a,b*,c)");
    arrive("tabs(a,b,c*)");
    CHECK_EQ_U64(test, open_beside(0), 2);
    CHECK_EQ_U64(test, layout.opened, dock_nothing);
}

static void the_mark_counts_where_two_chosen_tabs_meet(ctest_t *test) {
    begin("row(500:tabs(a,b),500:tabs(c,d))");
    press(1);
    press(3);
    arrive("tabs(a,b,c*,d)");
    CHECK_EQ_U64(test, open_beside(0), 2);
    arrive("row(500:tabs(a,b),500:tabs(c,d))");
    CHECK_EQ_U64(test, open_beside(0), 1);
    CHECK_EQ_U64(test, open_beside(2), 3);
}

static void a_new_panel_that_is_marked_open_is_opened(ctest_t *test) {
    begin("tabs(a,b,c)");
    press(1);
    arrive("tabs(a,b,c,d*)");
    CHECK_EQ_U64(test, open_beside(0), 3);
    CHECK_EQ_U64(test, layout.opened, 3);
    press(1);
    arrive("tabs(a,b,c,d*)");
    CHECK_EQ_U64(test, open_beside(0), 1);
    arrive("tabs(a,b,c,d,e)");
    CHECK_EQ_U64(test, open_beside(0), 1);
}

static void a_panel_that_was_closed_forgets_the_choice(ctest_t *test) {
    begin("tabs(a,b,c)");
    press(2);
    arrive("tabs(a,b)");
    CHECK_EQ_U64(test, open_beside(0), 0);
    arrive("tabs(a,b,c)");
    CHECK_EQ_U64(test, open_beside(0), 0);
}

static void a_text_that_cannot_be_read_keeps_the_choice(ctest_t *test) {
    begin("row(500:tabs(a,b),500:tabs(c,d))");
    press(3);
    dock_one_group(&layout, group_tabs);
    dock_choose(&layout, state);
    CHECK_EQ_U64(test, dock_open_tab(&layout, 0), 3);
    arrive("row(500:tabs(a,b),500:tabs(c,d))");
    CHECK_EQ_U64(test, open_beside(2), 3);
}

static void the_arrows_go_through_all_tabs_in_reading_order(ctest_t *test) {
    begin("row(300:column(500:tabs(c),500:tabs(a,z)),700:tabs(b))");
    CHECK_EQ_U64(test, dock_beside(&layout, 2, false), 0);
    CHECK_EQ_U64(test, dock_beside(&layout, 0, false), 1);
    CHECK_EQ_U64(test, dock_beside(&layout, 1, false), dock_nothing);
    CHECK_EQ_U64(test, dock_beside(&layout, 1, true), 0);
    CHECK_EQ_U64(test, dock_beside(&layout, 2, true), dock_nothing);
}

static void the_stack_shows_the_tab_that_was_opened_last(ctest_t *test) {
    begin("row(500:tabs(a,b),500:tabs(c,d))");
    press(3);
    dock_arrange(&layout, 3, 0, sdk_size(phone_width, phone_height));
    CHECK_EQ_U64(test, dock_open_tab(&layout, 0), 3);
    arrive("row(500:tabs(a,b*),500:tabs(c,d))");
    dock_arrange(&layout, dock_nothing, 0, sdk_size(phone_width, phone_height));
    CHECK_EQ_U64(test, dock_open_tab(&layout, 0), 1);
}

static void the_stack_opens_a_new_panel_that_is_marked(ctest_t *test) {
    begin("row(500:tabs(a,b),500:tabs(c))");
    press(1);
    arrive("row(500:tabs(a,b),500:tabs(c,d*))");
    dock_arrange(&layout, 1, 0, sdk_size(phone_width, phone_height));
    CHECK_EQ_U64(test, dock_open_tab(&layout, 0), 3);
}

static void the_mark_stays_on_its_tab_until_the_tab_goes(ctest_t *test) {
    begin("row(500:tabs(a,b),500:tabs(c,d))");
    CHECK_EQ_U64(test, dock_marked(&layout, dock_nothing, dock_nothing), 0);
    CHECK_EQ_U64(test, dock_marked(&layout, dock_nothing, 3), 2);
    CHECK_EQ_U64(test, dock_marked(&layout, 1, 3), 1);
    arrive("row(500:tabs(a),500:tabs(c,d,b))");
    CHECK_EQ_U64(test, dock_marked(&layout, 1, 3), 1);
    arrive("row(500:tabs(a),500:tabs(c,d*))");
    CHECK_EQ_U64(test, dock_marked(&layout, 1, 3), 3);
    CHECK_EQ_U64(test, open_beside(3), 3);
}

static void flow(uint32_t width, SdkSize size) {
    for (uint32_t i = 0; i < layout.panel_count; i++) {
        layout.panels[i].width = width & dock_half_mask;
    }
    dock_arrange(&layout, dock_nothing, 0, size);
    dock_flow(&layout, 0);
}

static void a_strip_shrinks_its_tabs_before_it_wraps(ctest_t *test) {
    begin("tabs(a,b,c,d,e,f,g,h)");
    flow(natural, sdk_size(dock_stack_width, phone_height));
    CHECK_EQ_U64(test, layout.stacked, false);
    CHECK_EQ_U64(test, layout.nodes[0].strip, bar);
    CHECK_EQ_U64(test, layout.panels[7].point, sdk_point(7 * 75, 0));
    CHECK_EQ_U64(test, layout.panels[7].width, 75);
}

static void the_tabs_of_a_stack_wrap_into_rows(ctest_t *test) {
    begin(twelve);
    flow(natural, sdk_size(phone_width, phone_height));
    CHECK_EQ_U64(test, layout.nodes[0].strip, 3 * bar);
    CHECK_EQ_U64(test, layout.panels[11].point, sdk_point(3 * natural, 2 * bar));
    CHECK_EQ_U64(test, layout.panels[11].width, natural);
    flow(natural, sdk_size(phone_width, 4 * bar));
    CHECK_EQ_U64(test, layout.nodes[0].strip, 2 * bar);
    CHECK_EQ_U64(test, layout.panels[11].width, 53);
    CHECK_EQ_U64(test, layout.panels[11].point, sdk_point(5 * 53, bar));
}

static uint32_t rows_outside(SdkSize size) {
    uint32_t outside = 0;
    begin("column(500:tabs(a,b,c,d,e,f,g,h),500:tabs(i,j))");
    layout.bar = tall_bar;
    dock_arrange(&layout, dock_nothing, 0, size);
    for (uint32_t i = 0; i < layout.node_count; i++) {
        dock_flow(&layout, i);
    }
    for (uint32_t i = 0; i < layout.panel_count; i++) {
        outside += kit_in_group(&layout, &layout.panels[i]) ? 0 : 1;
    }
    return outside;
}

static void a_group_has_room_for_its_rows_of_tall_tabs(ctest_t *test) {
    uint32_t outside = 0;
    for (uint32_t height = tall_bar; height <= tall_height; height++) {
        outside += rows_outside(sdk_size(dock_stack_width, height));
    }
    CHECK_EQ_U64(test, outside, 0);
    CHECK(test, !layout.stacked);
    CHECK_EQ_U64(test, rows_outside(sdk_size(dock_stack_width, tall_least - 1)), 0);
    CHECK(test, layout.stacked);
}

static uint32_t narrow_tabs(uint32_t width, SdkSize size) {
    uint32_t narrow = 0;
    begin(twelve);
    flow(width, size);
    for (uint32_t i = 0; i < all_tabs; i++) {
        const DockPanel *panel = &layout.panels[i];
        narrow += panel->width < bar || sdk_left(panel->point) + panel->width > sdk_width(size) ? 1 : 0;
    }
    return narrow;
}

static void no_tab_is_narrower_than_its_least_width(ctest_t *test) {
    uint32_t narrow = 0;
    for (uint32_t width = bar; width <= phone_width; width++) {
        narrow += narrow_tabs(1, sdk_size(width, phone_height));
        narrow += narrow_tabs(natural, sdk_size(width, phone_height));
        narrow += narrow_tabs(natural, sdk_size(width, 1));
    }
    CHECK_EQ_U64(test, narrow, 0);
}

static uint32_t strips_height(const char *text) {
    begin(text);
    dock_arrange(&layout, dock_nothing, sdk_point(bar, bar), sdk_size(tall_height, tall_height));
    for (uint32_t i = 0; i < layout.node_count; i++) {
        dock_flow(&layout, i);
    }
    return dock_strips_height(&layout);
}

static void the_strips_end_where_the_last_one_ends(ctest_t *test) {
    CHECK_EQ_U64(test, strips_height("tabs(a,b)"), bar);
    CHECK_EQ_U64(test, strips_height("row(500:tabs(a,b),500:tabs(c))"), bar);
    CHECK_EQ_U64(test, strips_height("row(500:tabs(a,b),500:column(500:tabs(c),500:tabs(d)))"), (tall_height - dock_gap) / 2 + dock_gap + bar);
}

static void a_point_finds_its_tab(ctest_t *test) {
    begin(twelve);
    flow(natural, sdk_size(phone_width, phone_height));
    CHECK_EQ_U64(test, dock_tab_at(&layout, 0), 0);
    CHECK_EQ_U64(test, dock_tab_at(&layout, sdk_point(natural - 1, bar)), 4);
    CHECK_EQ_U64(test, dock_tab_at(&layout, sdk_point(natural, bar)), 5);
    CHECK_EQ_U64(test, dock_tab_at(&layout, sdk_point(natural, 3 * bar)), dock_nothing);
}

CTEST_SUITE("choice",
            { "the_choice_survives_a_new_text", the_choice_survives_a_new_text },
            { "the_mark_counts_where_nobody_has_chosen", the_mark_counts_where_nobody_has_chosen },
            { "the_mark_counts_where_two_chosen_tabs_meet", the_mark_counts_where_two_chosen_tabs_meet },
            { "a_new_panel_that_is_marked_open_is_opened", a_new_panel_that_is_marked_open_is_opened },
            { "a_panel_that_was_closed_forgets_the_choice", a_panel_that_was_closed_forgets_the_choice },
            { "a_text_that_cannot_be_read_keeps_the_choice", a_text_that_cannot_be_read_keeps_the_choice },
            { "the_arrows_go_through_all_tabs_in_reading_order", the_arrows_go_through_all_tabs_in_reading_order },
            { "the_stack_shows_the_tab_that_was_opened_last", the_stack_shows_the_tab_that_was_opened_last },
            { "the_stack_opens_a_new_panel_that_is_marked", the_stack_opens_a_new_panel_that_is_marked },
            { "the_mark_stays_on_its_tab_until_the_tab_goes", the_mark_stays_on_its_tab_until_the_tab_goes },
            { "a_strip_shrinks_its_tabs_before_it_wraps", a_strip_shrinks_its_tabs_before_it_wraps },
            { "the_tabs_of_a_stack_wrap_into_rows", the_tabs_of_a_stack_wrap_into_rows },
            { "a_group_has_room_for_its_rows_of_tall_tabs", a_group_has_room_for_its_rows_of_tall_tabs },
            { "no_tab_is_narrower_than_its_least_width", no_tab_is_narrower_than_its_least_width },
            { "the_strips_end_where_the_last_one_ends", the_strips_end_where_the_last_one_ends },
            { "a_point_finds_its_tab", a_point_finds_its_tab })
