#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_late,
    kept_state = 7
};

static JuiEngine engine;

static void early_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_first, slot_late};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_first, "first", "Text");
    kit_text(&engine, slot_first, "text", "first");
    jui_engine_frame(&engine);
}

static void a_child_not_yet_defined_holds_its_place(ctest_t *test) {
    early_screen();
    uint32_t late = jui_component_row(&engine.tables, slot_late);
    CHECK(test, late != jui_row_none);
    CHECK_EQ_U64(test, jui_component_kind(&engine.tables, late), jui_kind_pending);
    CHECK(test, kit_node_of(&engine, slot_late) != jui_row_none);
    CHECK(test, sdk_height(engine.frame.size[kit_node_of(&engine, slot_late)]) > 0);
}

static void the_definition_upgrades_the_placeholder_in_place(ctest_t *test) {
    early_screen();
    uint32_t late = jui_component_row(&engine.tables, slot_late);
    uint32_t node = kit_node_of(&engine, slot_late);
    jui_component_set_state(&engine.tables, late, kept_state);
    kit_component(&engine, slot_late, "late", "Text");
    kit_text(&engine, slot_late, "text", "late");
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_component_row(&engine.tables, slot_late), late);
    CHECK_EQ_U64(test, jui_component_kind(&engine.tables, late), jui_basic_text);
    CHECK_EQ_U64(test, jui_component_state(&engine.tables, late), kept_state);
    CHECK_EQ_U64(test, kit_node_of(&engine, slot_late), node);
}

CTEST_SUITE("pending",
            { "a_child_not_yet_defined_holds_its_place", a_child_not_yet_defined_holds_its_place },
            { "the_definition_upgrades_the_placeholder_in_place", the_definition_upgrades_the_placeholder_in_place })
