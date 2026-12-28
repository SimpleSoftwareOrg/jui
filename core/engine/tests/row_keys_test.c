#include "core/components/basic/basic.h"
#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "row_keys_kit.h"

static void three_rows(uint32_t height) {
    static const uint32_t three[] = {slot_first, slot_second, slot_third};
    begin(height);
    column(slot_root, three, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static void arrows_home_and_end_move_between_rows(ctest_t *test) {
    three_rows(tall_height);
    CHECK(test, is_on(slot_first));
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
    press(key_down, 0);
    CHECK(test, is_on(slot_third));
    press(key_up, 0);
    CHECK(test, is_on(slot_second));
    press(key_end, 0);
    CHECK(test, is_on(slot_third));
    press(key_home, 0);
    CHECK(test, is_on(slot_first));
    CHECK_EQ_U64(test, engine.focus.keyboard, jui_focus_shown);
}

static void enter_opens_the_row_reached_by_arrow(ctest_t *test) {
    three_rows(tall_height);
    press(key_down, 0);
    jui_engine_outbox_clear(&engine);
    press(key_enter, 0);
    CHECK_EQ_U64(test, engine.action_count, 1);
    CHECK(test, is_on(slot_second));
}

static int64_t top_seen(uint32_t node) {
    return (int64_t)sdk_top(engine.frame.point[node]) - jui_frame_content_shift(&engine.frame, node).down;
}

static bool seen(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    return top_seen(node) + sdk_height(engine.frame.size[node]) <= short_height;
}

static void a_tall_page(void) {
    static const uint32_t all[] = {slot_above, slot_group, slot_below};
    static const uint32_t two[] = {slot_first, slot_second};
    begin(short_height);
    words(slot_above, "above", "Above");
    words(slot_below, "below", "Below");
    column(slot_group, two, 2);
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, all, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static uint32_t page_at(void) {
    return jui_frame_scrolled(&engine, kit_node_of(&engine, slot_root));
}

static void the_row_reached_is_scrolled_into_view(ctest_t *test) {
    a_tall_page();
    CHECK(test, seen(slot_first));
    uint32_t before = page_at();
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
    CHECK(test, page_at() > before);
}

static void past_the_last_row_the_page_scrolls(ctest_t *test) {
    a_tall_page();
    uint32_t offset = page_at();
    press(key_up, 0);
    CHECK(test, is_on(slot_first));
    CHECK(test, page_at() < offset);
    press(key_home, 0);
    CHECK(test, is_on(slot_first));
    CHECK_EQ_U64(test, page_at(), 0);
    a_tall_page();
    press(key_down, 0);
    offset = page_at();
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
    CHECK(test, page_at() > offset);
}

static void a_head_above_a_list(void) {
    static const uint32_t head[] = {slot_first};
    static const uint32_t list[] = {slot_second, slot_third, slot_fourth};
    static const uint32_t all[] = {slot_above, slot_group};
    begin(tall_height);
    column(slot_above, head, 1);
    column(slot_group, list, 3);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, all, 2);
    jui_engine_frame(&engine);
    for (uint32_t i = 0; i < 4; i++) {
        press(key_tab, 0);
    }
}

static void home_stays_in_the_list_under_its_head(ctest_t *test) {
    a_head_above_a_list();
    CHECK(test, is_on(slot_fourth));
    press(key_home, 0);
    CHECK(test, is_on(slot_second));
    press(key_end, 0);
    CHECK(test, is_on(slot_fourth));
}

static void two_stacked_lists(uint32_t height) {
    static const uint32_t one[] = {slot_first, slot_second};
    static const uint32_t two[] = {slot_third, slot_fourth};
    static const uint32_t all[] = {slot_group, slot_other_group};
    begin(height);
    column(slot_group, one, 2);
    column(slot_other_group, two, 2);
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, all, 2);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static void end_stays_in_its_list_and_down_goes_on(ctest_t *test) {
    two_stacked_lists(tall_height);
    CHECK(test, is_on(slot_first));
    press(key_end, 0);
    CHECK(test, is_on(slot_second));
    press(key_down, 0);
    CHECK(test, is_on(slot_third));
}

static void end_on_the_last_row_of_a_list_scrolls(ctest_t *test) {
    two_stacked_lists(short_height);
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
    uint32_t before = page_at();
    press(key_end, 0);
    CHECK(test, is_on(slot_second));
    CHECK(test, page_at() > before);
}

static void home_on_the_first_row_of_a_list_scrolls(ctest_t *test) {
    two_stacked_lists(short_height);
    CHECK(test, is_on(slot_first));
    press(key_down, 0);
    press(key_down, 0);
    CHECK(test, is_on(slot_third));
    uint32_t before = page_at();
    CHECK(test, before > 0);
    press(key_home, 0);
    CHECK(test, is_on(slot_third));
    CHECK(test, page_at() < before);
}

static uint32_t last_built_in(uint32_t holder) {
    uint32_t last = 0;
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        bool row = (engine.frame.rows[node] & jui_row_answers) != 0;
        bool mine = row && engine.frame.parent[node] == holder && engine.frame.index[node] > last;
        last = mine ? engine.frame.index[node] : last;
    }
    return last;
}

static void a_templated_list_ends_at_its_last_built_row(ctest_t *test) {
    static const uint32_t root[] = {slot_list};
    begin(view_height);
    templated_rows(slot_list, slot_row, "/items", 30);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    jui_engine_frame(&engine);
    press(key_tab, 0);
    CHECK_EQ_U64(test, focused_index(), 0);
    uint32_t last = last_built_in(holder_of_focus());
    CHECK(test, last > 0);
    press(key_end, 0);
    CHECK_EQ_U64(test, focused_index(), last);
}

static void two_groups(const char *kind) {
    static const uint32_t all[] = {slot_group, slot_label, slot_other_group};
    static const uint32_t one[] = {slot_first, slot_second};
    static const uint32_t two[] = {slot_third, slot_fourth};
    begin(tall_height);
    words(slot_label, "label", "Later");
    group(slot_group, kind, one, 2);
    group(slot_other_group, kind, two, 2);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, all, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static void rows_of_two_groups_are_one_way(ctest_t *test) {
    static const char *const kinds[] = {"Column", "List"};
    for (uint32_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) {
        two_groups(kinds[i]);
        press(key_down, 0);
        press(key_down, 0);
        CHECK(test, is_on(slot_third));
        press(key_up, 0);
        CHECK(test, is_on(slot_second));
        press(key_end, 0);
        CHECK(test, is_on(slot_second));
        press(key_home, 0);
        CHECK(test, is_on(slot_first));
    }
}

static void a_long_list_is_walked_as_it_is_built(ctest_t *test) {
    long_list();
    CHECK_EQ_U64(test, focused_index(), 0);
    for (uint32_t i = 1; i <= steps; i++) {
        press(key_down, 0);
        CHECK_EQ_U64(test, focused_index(), i);
    }
    press(key_end, 0);
    CHECK(test, focused_index() > steps && focused_index() < item_count - 1);
}

static void a_field_between(void) {
    static const uint32_t three[] = {slot_first, slot_field, slot_second};
    begin(tall_height);
    kit_component(&engine, slot_field, "field", "TextField");
    kit_bound(&engine, slot_field, "value", "/note");
    kit_data_text(&engine, "/note", "a");
    column(slot_root, three, 3);
    jui_engine_frame(&engine);
    press(key_tab, 0);
}

static bool note_is(const char *want) {
    static const char path[] = "/note";
    JuiBytes where = {(const uint8_t *)path, sizeof path - 1};
    uint32_t found = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), where);
    return kit_text_is(jui_data_text(&engine.data, found), want) != 0;
}

static void a_field_between_rows_keeps_its_keys(ctest_t *test) {
    a_field_between();
    press(key_tab, 0);
    CHECK(test, is_on(slot_field));
    press(key_home, 0);
    kit_type(&engine, "x");
    press(key_end, 0);
    kit_type(&engine, "b");
    CHECK(test, note_is("xab"));
    press(key_down, 0);
    CHECK(test, is_on(slot_field));
    press(key_up, 0);
    CHECK(test, is_on(slot_field));
}

static void the_arrows_pass_over_a_field(ctest_t *test) {
    a_field_between();
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
    press(key_up, 0);
    CHECK(test, is_on(slot_first));
}

static void a_disabled_row_is_reached_and_does_nothing(ctest_t *test) {
    three_rows(tall_height);
    kit_bound(&engine, slot_second, "@checks", "/checks");
    kit_data_container(&engine, "/checks", records_value_array);
    kit_data_flag(&engine, "/checks/0/condition", 0);
    jui_engine_frame(&engine);
    press(key_tab, 0);
    CHECK(test, is_on(slot_second));
    press(key_up, 0);
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
    jui_engine_outbox_clear(&engine);
    press(key_enter, 0);
    CHECK_EQ_U64(test, engine.action_count, 0);
}

static void a_busy_row_leaves_the_arrows_to_the_page(ctest_t *test) {
    three_rows(tall_height);
    press(key_down, 0);
    kit_bound(&engine, slot_second, "juiBusy", "/busy");
    kit_data_flag(&engine, "/busy", 1);
    jui_engine_frame(&engine);
    press(key_down, 0);
    CHECK(test, is_on(slot_second));
}

static void arrows_with_a_modifier_do_what_they_did(ctest_t *test) {
    static const uint32_t held[] = {records_modifier_shift, records_modifier_control, records_modifier_alt};
    for (uint32_t i = 0; i < sizeof held / sizeof held[0]; i++) {
        three_rows(tall_height);
        press(key_down, held[i]);
        CHECK(test, is_on(slot_first));
        press(key_end, held[i]);
        CHECK(test, is_on(slot_first));
    }
}

CTEST_SUITE("row_keys",
           { "arrows_home_and_end_move_between_rows", arrows_home_and_end_move_between_rows },
           { "enter_opens_the_row_reached_by_arrow", enter_opens_the_row_reached_by_arrow },
           { "the_row_reached_is_scrolled_into_view", the_row_reached_is_scrolled_into_view },
           { "past_the_last_row_the_page_scrolls", past_the_last_row_the_page_scrolls },
           { "home_stays_in_the_list_under_its_head", home_stays_in_the_list_under_its_head },
           { "end_stays_in_its_list_and_down_goes_on", end_stays_in_its_list_and_down_goes_on },
           { "end_on_the_last_row_of_a_list_scrolls", end_on_the_last_row_of_a_list_scrolls },
           { "home_on_the_first_row_of_a_list_scrolls", home_on_the_first_row_of_a_list_scrolls },
           { "a_templated_list_ends_at_its_last_built_row", a_templated_list_ends_at_its_last_built_row },
           { "rows_of_two_groups_are_one_way", rows_of_two_groups_are_one_way },
           { "a_long_list_is_walked_as_it_is_built", a_long_list_is_walked_as_it_is_built },
           { "a_field_between_rows_keeps_its_keys", a_field_between_rows_keeps_its_keys },
           { "the_arrows_pass_over_a_field", the_arrows_pass_over_a_field },
           { "a_disabled_row_is_reached_and_does_nothing", a_disabled_row_is_reached_and_does_nothing },
           { "a_busy_row_leaves_the_arrows_to_the_page", a_busy_row_leaves_the_arrows_to_the_page },
           { "arrows_with_a_modifier_do_what_they_did", arrows_with_a_modifier_do_what_they_did })
