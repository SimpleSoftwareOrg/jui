#include <stdio.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_row,
    slot_tags,
    slot_tag,
    slot_first,
    many_children = 200,
    group_count = 30,
    tag_count = 10,
    screen_width = 300,
    screen_height = 200
};

static JuiEngine engine;
static char path[64];

static void start(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_row, "/groups");
}

static void rows_of_tags(void) {
    static const uint32_t children[] = {slot_tags};
    start();
    kit_component(&engine, slot_row, "row", "Column");
    kit_children(&engine, slot_row, children, 1);
    kit_component(&engine, slot_tags, "tags", "List");
    kit_text(&engine, slot_tags, "direction", "horizontal");
    kit_template(&engine, slot_tags, slot_tag, "tags");
    kit_component(&engine, slot_tag, "tag", "Text");
    kit_text(&engine, slot_tag, "text", "A long tag");
    for (uint32_t i = 0; i < group_count; i++) {
        snprintf(path, sizeof path, "/groups/%u/tags", i);
        kit_data_length(&engine, path, tag_count);
    }
    jui_engine_frame(&engine);
}

static const JuiScroll *tags_of(uint32_t group) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        uint32_t node = frame->scrolls[i].node;
        if (frame->row[node] == jui_component_row(&engine.tables, slot_tags) && frame->index[frame->parent[node]] == group) {
            return &frame->scrolls[i];
        }
    }
    return 0;
}

static uint32_t offset_of(uint32_t group) {
    const JuiScroll *scroll = tags_of(group);
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static void scroll_tags(uint32_t group, uint32_t offset) {
    jui_frame_scroll_to(&engine, tags_of(group)->node, offset);
    jui_engine_frame(&engine);
}

static void one_item_scrolls_alone(ctest_t *test) {
    rows_of_tags();
    CHECK(test, tags_of(3) != 0);
    scroll_tags(3, 150);
    CHECK_EQ_U64(test, offset_of(2), 0);
    CHECK_EQ_U64(test, offset_of(3), 150);
    CHECK_EQ_U64(test, offset_of(4), 0);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void an_item_out_of_view_keeps_its_offset(ctest_t *test) {
    rows_of_tags();
    scroll_tags(3, 150);
    kit_scroll(&engine, 10, 1, 10000);
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, offset_of(3), UINT32_MAX);
    CHECK_EQ_U64(test, offset_of(group_count - 1), 0);
    kit_scroll(&engine, 10, 1, -10000);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, offset_of(3), 150);
    CHECK_EQ_U64(test, offset_of(2), 0);
}

static void the_oldest_out_of_view_makes_room(ctest_t *test) {
    rows_of_tags();
    uint32_t row = jui_component_row(&engine.tables, slot_tags);
    for (uint32_t i = 0; i < jui_item_state_cap; i++) {
        engine.item_states.items[i] = (JuiItemState){row, i + 1, 9};
    }
    engine.item_states.count = jui_item_state_cap;
    scroll_tags(3, 150);
    CHECK_EQ_U64(test, offset_of(3), 150);
    CHECK_EQ_U64(test, engine.item_states.count, jui_item_state_cap);
    CHECK_EQ_U64(test, engine.item_states.items[0].item, 2);
    CHECK_EQ_U64(test, engine.item_states.dropped, 0);
}

static void many_listed(uint32_t items) {
    static uint32_t children[many_children];
    static char name[16];
    start();
    kit_component(&engine, slot_row, "row", "List");
    for (uint32_t i = 0; i < many_children; i++) {
        children[i] = slot_first + i;
        snprintf(name, sizeof name, "text%u", i);
        kit_component(&engine, slot_first + i, name, "Text");
        kit_text(&engine, slot_first + i, "text", "Line");
    }
    kit_children(&engine, slot_row, children, many_children);
    for (uint32_t i = 0; i < items; i++) {
        snprintf(path, sizeof path, "/groups/%u/name", i);
        kit_data_text(&engine, path, "Group");
    }
    jui_engine_frame(&engine);
}

static void many_listed_children_draw_in_an_item(ctest_t *test) {
    many_listed(1);
    CHECK_EQ_U64(test, engine.frame.nodes, 1 + 1 + many_children);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    uint32_t node = kit_node_of(&engine, slot_row);
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, node);
    CHECK(test, scroll != 0 && jui_scroll_limit(scroll) > 0);
    jui_frame_scroll_to(&engine, node, jui_scroll_limit(scroll));
    jui_engine_frame(&engine);
    uint32_t last = engine.frame.nodes - 1;
    JuiShift moved = jui_frame_content_shift(&engine.frame, last);
    CHECK(test, (int64_t)sdk_top(engine.frame.point[last]) - moved.down < screen_height);
}

static void items_over_the_node_cap_are_left_out_whole(ctest_t *test) {
    many_listed(3);
    CHECK_EQ_U64(test, engine.frame.count[0], 2);
    CHECK_EQ_U64(test, engine.frame.nodes, 1 + 2 * (1 + many_children));
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK(test, engine.frame.draw_count > 0);
}

CTEST_SUITE("item_scroll",
            { "one_item_scrolls_alone", one_item_scrolls_alone },
            { "an_item_out_of_view_keeps_its_offset", an_item_out_of_view_keeps_its_offset },
            { "the_oldest_out_of_view_makes_room", the_oldest_out_of_view_makes_room },
            { "many_listed_children_draw_in_an_item", many_listed_children_draw_in_an_item },
            { "items_over_the_node_cap_are_left_out_whole", items_over_the_node_cap_are_left_out_whole })
