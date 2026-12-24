#include "core/engine/walk.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_modal,
    slot_trigger,
    slot_content,
    slot_card,
    width = 400,
    height = 600,
    trigger_left = 10,
    trigger_top = 10
};

static JuiEngine engine;

static void screen(void) {
    static const uint32_t children[] = {slot_modal};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_trigger, "trigger", "Text");
    kit_text(&engine, slot_trigger, "text", "Open");
    kit_component(&engine, slot_content, "content", "Text");
    kit_text(&engine, slot_content, "text", "Inside");
    kit_component(&engine, slot_modal, "modal", "Modal");
    kit_child_at(&engine, slot_modal, "trigger", slot_trigger);
    kit_child_at(&engine, slot_modal, "content", slot_content);
    jui_engine_frame(&engine);
}

static bool mounted_at(uint32_t node) {
    JuiWalkNode walked = {0};
    return jui_walk_node(&engine, node, &walked) && walked.mounted;
}

static void a_closed_modal_does_not_mount_its_content(ctest_t *test) {
    screen();
    CHECK(test, mounted_at(kit_node_of(&engine, slot_root)));
    CHECK(test, mounted_at(kit_node_of(&engine, slot_trigger)));
    CHECK(test, !mounted_at(kit_node_of(&engine, slot_content)));
}

static void an_open_modal_mounts_its_content(ctest_t *test) {
    screen();
    kit_click(&engine, trigger_left, trigger_top);
    jui_engine_frame(&engine);
    CHECK(test, mounted_at(kit_node_of(&engine, slot_content)));
}

static uint32_t targets_of(uint32_t row, uint32_t *node) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        bool same = engine.frame.row[engine.frame.targets[i].node] == row;
        *node = same ? engine.frame.targets[i].node : *node;
        found += same ? 1 : 0;
    }
    return found;
}

static uint32_t role_of(uint32_t node) {
    uint32_t role = sdk_role_group;
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        role = engine.frame.a11y[i].node == node ? engine.frame.a11y[i].role : role;
    }
    return role;
}

static void an_open_modal_is_focused_on_its_dialog_only(ctest_t *test) {
    screen();
    uint32_t trigger = kit_node_of(&engine, slot_modal);
    uint32_t row = engine.frame.row[trigger];
    uint32_t node = 0;
    CHECK_EQ_U64(test, targets_of(row, &node), 1);
    CHECK_EQ_U64(test, node, trigger);
    kit_click(&engine, trigger_left, trigger_top);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, targets_of(row, &node), 1);
    CHECK_EQ_U64(test, node, engine.frame.parent[kit_node_of(&engine, slot_content)]);
    CHECK_EQ_U64(test, engine.frame.parent[node], kit_node_of(&engine, slot_modal));
    CHECK_EQ_U64(test, role_of(node), sdk_role_dialog);
    CHECK_EQ_U64(test, engine.focus.row, row);
    CHECK_EQ_U64(test, engine.focus.item, engine.frame.item[node]);
    CHECK(test, engine.frame.item[node] != engine.frame.item[trigger]);
    CHECK_EQ_U64(test, engine.frame.item[kit_node_of(&engine, slot_content)], engine.frame.item[trigger]);
}

static void a_cut_cycle_is_hidden_but_mounted(ctest_t *test) {
    static const uint32_t children[] = {slot_card};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, width, height);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 1);
    kit_component(&engine, slot_card, "card", "Card");
    kit_child_at(&engine, slot_card, "child", slot_root);
    jui_engine_frame(&engine);
    uint32_t stand_in = engine.frame.nodes - 1;
    CHECK(test, jui_frame_hidden(&engine.frame, stand_in));
    CHECK(test, mounted_at(stand_in));
}

CTEST_SUITE("mounted",
            { "a_closed_modal_does_not_mount_its_content", a_closed_modal_does_not_mount_its_content },
            { "an_open_modal_mounts_its_content", an_open_modal_mounts_its_content },
            { "an_open_modal_is_focused_on_its_dialog_only", an_open_modal_is_focused_on_its_dialog_only },
            { "a_cut_cycle_is_hidden_but_mounted", a_cut_cycle_is_hidden_but_mounted })
