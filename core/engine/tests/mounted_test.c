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
            { "a_cut_cycle_is_hidden_but_mounted", a_cut_cycle_is_hidden_but_mounted })
