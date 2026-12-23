#include <stdio.h>

#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_row,
    slot_tags,
    slot_tag,
    groups = 6,
    tags = 10,
    screen_width = 300,
    screen_height = 200,
    step_us = 100000,
    held_group = 2,
    pulled = 60
};

static JuiEngine engine;
static char path[64];
static char name[16];

static void put_group(uint32_t place, uint32_t group) {
    snprintf(path, sizeof path, "/groups/%u/id", place);
    snprintf(name, sizeof name, "group-%u", group);
    kit_data_text(&engine, path, name);
    snprintf(path, sizeof path, "/groups/%u/tags", place);
    kit_data_length(&engine, path, tags);
}

static void put_groups(uint32_t first, uint32_t count) {
    kit_data_length(&engine, "/groups", count);
    for (uint32_t i = 0; i < count; i++) {
        put_group(i, first + i);
    }
    jui_engine_frame(&engine);
}

static void start(void) {
    static const uint32_t children[] = {slot_tags};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_row, "/groups");
    kit_component(&engine, slot_row, "row", "Column");
    kit_children(&engine, slot_row, children, 1);
    kit_component(&engine, slot_tags, "tags", "List");
    kit_text(&engine, slot_tags, "direction", "horizontal");
    kit_template(&engine, slot_tags, slot_tag, "tags");
    kit_component(&engine, slot_tag, "tag", "Text");
    kit_text(&engine, slot_tag, "text", "A long tag");
    put_groups(1, groups);
}

static const JuiScroll *tags_at(uint32_t place) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        uint32_t node = frame->scrolls[i].node;
        if (frame->row[node] == jui_component_row(&engine.tables, slot_tags) && frame->index[frame->parent[node]] == place) {
            return &frame->scrolls[i];
        }
    }
    return 0;
}

static uint32_t offset_at(uint32_t place) {
    const JuiScroll *scroll = tags_at(place);
    return scroll != 0 ? scroll->offset : UINT32_MAX;
}

static void point_at(uint32_t phase, uint32_t left, uint32_t top, uint32_t step) {
    kit_pointer_at(&engine, phase, (KitPlace){left, top, (uint64_t)step * step_us});
    jui_engine_frame(&engine);
}

static uint32_t pull(void) {
    uint32_t top = sdk_top(tags_at(held_group)->rect.point) + 1;
    point_at(records_pointer_down, 200, top, 1);
    point_at(records_pointer_move, 200 - pulled / 2, top, 2);
    point_at(records_pointer_move, 200 - pulled, top, 3);
    return top;
}

static void an_offset_goes_with_its_item(ctest_t *test) {
    start();
    jui_frame_scroll_to(&engine, tags_at(held_group)->node, pulled);
    jui_engine_frame(&engine);
    put_groups(0, groups + 1);
    CHECK_EQ_U64(test, offset_at(held_group), 0);
    CHECK_EQ_U64(test, offset_at(held_group + 1), pulled);
}

static void a_running_drag_goes_with_its_item(ctest_t *test) {
    start();
    uint32_t top = pull();
    uint32_t before = offset_at(held_group);
    CHECK(test, before > 0 && engine.drag.dragging);
    put_groups(0, groups + 1);
    CHECK_EQ_U64(test, offset_at(held_group), 0);
    CHECK_EQ_U64(test, offset_at(held_group + 1), before);
    point_at(records_pointer_move, 200 - pulled - 20, top, 4);
    CHECK_EQ_U64(test, offset_at(held_group), 0);
    CHECK_EQ_U64(test, offset_at(held_group + 1), before + 20);
}

static void a_drag_whose_item_is_gone_moves_nothing(ctest_t *test) {
    start();
    uint32_t top = pull();
    CHECK(test, engine.drag.dragging);
    put_groups(1 + held_group + 1, groups - held_group - 1);
    point_at(records_pointer_move, 200 - pulled - 20, top, 4);
    point_at(records_pointer_up, 200 - pulled - 20, top, 5);
    for (uint32_t place = 0; place < groups - held_group - 1; place++) {
        CHECK_EQ_U64(test, offset_at(place), 0);
    }
}

CTEST_SUITE("item_follow",
            { "an_offset_goes_with_its_item", an_offset_goes_with_its_item },
            { "a_running_drag_goes_with_its_item", a_running_drag_goes_with_its_item },
            { "a_drag_whose_item_is_gone_moves_nothing", a_drag_whose_item_is_gone_moves_nothing })
