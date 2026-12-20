#include "core/engine/engine.h"
#include "core/engine/walk.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { slot_root, slot_first, slot_second, slot_card };

static JuiEngine engine;

static void screen(const char *type) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", type);
    const uint32_t parts[] = {slot_first, slot_second};
    kit_children(&engine, slot_root, parts, 2);
    kit_component(&engine, slot_first, "first", "Text");
    kit_text(&engine, slot_first, "text", "First");
    kit_component(&engine, slot_second, "second", "Text");
    kit_text(&engine, slot_second, "text", "Second");
    jui_engine_frame(&engine);
}

static bool mounted(uint32_t slot) {
    JuiWalkNode walked = {0};
    return jui_walk_node(&engine, kit_node_of(&engine, slot), &walked) && walked.mounted;
}

static void a_closed_modal_mounts_its_trigger_only(ctest_t *test) {
    screen("Modal");
    CHECK(test, mounted(slot_root));
    CHECK(test, mounted(slot_first));
    CHECK(test, !mounted(slot_second));
}

static void tabs_mount_the_selected_child_only(ctest_t *test) {
    screen("Tabs");
    CHECK(test, mounted(slot_first));
    CHECK(test, !mounted(slot_second));
}

static void a_column_mounts_every_child(ctest_t *test) {
    screen("Column");
    CHECK(test, mounted(slot_first));
    CHECK(test, mounted(slot_second));
}

static void a_cyclic_stand_in_is_hidden_but_mounted(ctest_t *test) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", "Column");
    const uint32_t inner[] = {slot_card};
    kit_children(&engine, slot_root, inner, 1);
    kit_component(&engine, slot_card, "card", "Card");
    const uint32_t loop[] = {slot_root};
    kit_children(&engine, slot_card, loop, 1);
    jui_engine_frame(&engine);
    uint32_t stand_in = jui_walk_count(&engine) - 1;
    JuiWalkNode walked = {0};
    CHECK(test, jui_walk_node(&engine, stand_in, &walked) && walked.component == slot_root);
    CHECK(test, jui_frame_hidden(&engine.frame, stand_in));
    CHECK(test, walked.mounted);
}

CTEST_SUITE("mounted",
            {"a_closed_modal_mounts_its_trigger_only", a_closed_modal_mounts_its_trigger_only},
            {"tabs_mount_the_selected_child_only", tabs_mount_the_selected_child_only},
            {"a_column_mounts_every_child", a_column_mounts_every_child},
            {"a_cyclic_stand_in_is_hidden_but_mounted", a_cyclic_stand_in_is_hidden_but_mounted})
