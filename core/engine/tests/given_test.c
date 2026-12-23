#include <stdio.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_title,
    slot_part,
    slot_list,
    slot_item,
    slot_other,
    slot_foot,
    slot_line,
    view_width = 390,
    view_height = 500,
    low_height = 110,
    many_items = 30,
    two_items = 2,
    far_away = 100000,
    held_width = 100,
    text_bytes = 32
};

static JuiEngine engine;
static char path[text_bytes];

static void items(uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        snprintf(path, sizeof path, "/items/%u/name", i);
        kit_data_text(&engine, path, "Item");
    }
}

static void list(uint32_t slot, const char *name) {
    kit_component(&engine, slot, name, "List");
    kit_number(&engine, slot, "weight", 1);
    kit_template(&engine, slot, slot_item, "/items");
}

static void page(const char *part, uint32_t count) {
    static const uint32_t children[] = {slot_title, slot_part, slot_foot};
    static const uint32_t inside[] = {slot_list, slot_other};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 3);
    kit_component(&engine, slot_title, "title", "Text");
    kit_text(&engine, slot_title, "text", "Title");
    kit_component(&engine, slot_part, "part", part);
    kit_number(&engine, slot_part, "weight", 1);
    kit_children(&engine, slot_part, inside, 1);
    list(slot_list, "list");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_component(&engine, slot_foot, "foot", "Column");
    kit_number(&engine, slot_foot, "weight", 2);
    items(count);
    jui_engine_frame(&engine);
}

static uint32_t height_of(uint32_t slot) {
    return sdk_height(engine.frame.size[kit_node_of(&engine, slot)]);
}

static uint32_t bottom_of(uint32_t slot) {
    return sdk_top(engine.frame.point[kit_node_of(&engine, slot)]) + height_of(slot);
}

static uint32_t foot_top(void) {
    return sdk_top(engine.frame.point[kit_node_of(&engine, slot_foot)]) - sdk_token(sdk_token_gap);
}

static const JuiScroll *scroll_of(uint32_t slot) {
    return jui_frame_scroll_of(&engine.frame, kit_node_of(&engine, slot));
}

static void one_wheel_shows_the_last_item(ctest_t *test) {
    kit_scroll(&engine, held_width, sdk_top(engine.frame.point[kit_node_of(&engine, slot_list)]) + 1, far_away);
    jui_engine_frame(&engine);
    const JuiScroll *scroll = scroll_of(slot_list);
    CHECK(test, scroll != 0 && scroll->offset == jui_scroll_limit(scroll) && scroll->offset > 0);
}

static void a_list_ends_where_its_row_ends(ctest_t *test) {
    page("Row", many_items);
    CHECK_EQ_U64(test, bottom_of(slot_list), foot_top());
    CHECK_EQ_U64(test, bottom_of(slot_part), foot_top());
    CHECK(test, scroll_of(slot_part) == 0);
    one_wheel_shows_the_last_item(test);
}

static void every_align_keeps_the_list_in_the_row(ctest_t *test) {
    static const char *const aligns[] = {"start", "center", "end", "stretch"};
    page("Row", many_items);
    for (uint32_t i = 0; i < sizeof aligns / sizeof aligns[0]; i++) {
        kit_text(&engine, slot_part, "align", aligns[i]);
        jui_engine_frame(&engine);
        CHECK_EQ_U64(test, bottom_of(slot_list), foot_top());
    }
}

static void two_lists_share_a_row(ctest_t *test) {
    static const uint32_t inside[] = {slot_list, slot_other};
    page("Row", many_items);
    list(slot_other, "other");
    kit_children(&engine, slot_part, inside, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, bottom_of(slot_list), foot_top());
    CHECK_EQ_U64(test, bottom_of(slot_other), foot_top());
    CHECK(test, scroll_of(slot_part) == 0);
}

static void a_short_list_keeps_its_height(ctest_t *test) {
    page("Row", two_items);
    kit_text(&engine, slot_part, "align", "start");
    jui_engine_frame(&engine);
    uint32_t rows = sdk_token(sdk_token_line_height_body) * two_items + sdk_token(sdk_token_gap);
    CHECK_EQ_U64(test, height_of(slot_list), rows);
}

static void in_a_low_window_the_list_keeps_three_controls(ctest_t *test) {
    page("Row", many_items);
    kit_viewport(&engine, view_width, low_height);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, height_of(slot_list), sdk_token(sdk_token_control_height) * jui_weight_floor);
    CHECK(test, scroll_of(slot_root) != 0 && scroll_of(slot_part) == 0);
}

static void a_card_holds_its_list(ctest_t *test) {
    page("Card", many_items);
    kit_component(&engine, slot_part, "part", "Card");
    kit_number(&engine, slot_part, "weight", 1);
    kit_child_at(&engine, slot_part, "child", slot_list);
    jui_engine_frame(&engine);
    CHECK(test, scroll_of(slot_part) == 0);
    CHECK_EQ_U64(test, bottom_of(slot_list) + sdk_token(sdk_token_card_padding), foot_top());
}

static void a_column_scrolls_a_list_no_higher_than_itself(ctest_t *test) {
    static const uint32_t inside[] = {slot_line, slot_list};
    page("Column", many_items);
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "Line");
    kit_component(&engine, slot_list, "list", "List");
    kit_number(&engine, slot_list, "weight", 0);
    kit_template(&engine, slot_list, slot_item, "/items");
    kit_children(&engine, slot_part, inside, 2);
    jui_engine_frame(&engine);
    const JuiScroll *outer = scroll_of(slot_part);
    const JuiScroll *inner = scroll_of(slot_list);
    CHECK(test, outer != 0 && inner != 0 && sdk_height(inner->rect.size) == sdk_height(outer->rect.size));
}

static void what_does_not_scroll_still_makes_the_row_scroll(ctest_t *test) {
    static const uint32_t inside[] = {slot_list, slot_other};
    static const uint32_t lines[] = {slot_line, slot_line, slot_line, slot_line, slot_line, slot_line, slot_line};
    page("Row", many_items);
    kit_component(&engine, slot_other, "other", "Column");
    kit_component(&engine, slot_line, "line", "Text");
    kit_text(&engine, slot_line, "text", "Line");
    kit_children(&engine, slot_other, lines, 7);
    kit_children(&engine, slot_part, inside, 2);
    jui_engine_frame(&engine);
    const JuiScroll *outer = scroll_of(slot_part);
    CHECK(test, outer != 0 && outer->content == height_of(slot_other));
    CHECK(test, outer != 0 && height_of(slot_list) == sdk_height(outer->rect.size));
}

CTEST_SUITE("given",
           { "a_list_ends_where_its_row_ends", a_list_ends_where_its_row_ends },
           { "every_align_keeps_the_list_in_the_row", every_align_keeps_the_list_in_the_row },
           { "two_lists_share_a_row", two_lists_share_a_row },
           { "a_short_list_keeps_its_height", a_short_list_keeps_its_height },
           { "in_a_low_window_the_list_keeps_three_controls", in_a_low_window_the_list_keeps_three_controls },
           { "a_card_holds_its_list", a_card_holds_its_list },
           { "a_column_scrolls_a_list_no_higher_than_itself", a_column_scrolls_a_list_no_higher_than_itself },
           { "what_does_not_scroll_still_makes_the_row_scroll", what_does_not_scroll_still_makes_the_row_scroll })
