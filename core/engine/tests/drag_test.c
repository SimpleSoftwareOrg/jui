#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_level,
    slot_note,
    start_x = 20,
    far_x = 380,
    row_y = 16,
    below_y = 200
};

static JuiEngine engine;

static void level_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    uint32_t children[] = {slot_level, slot_note};
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, 2);
    kit_component(&engine, slot_level, "level", "Slider");
    kit_bound(&engine, slot_level, "value", "/level");
    kit_number(&engine, slot_level, "max", 100);
    kit_component(&engine, slot_note, "note", "Text");
    kit_text(&engine, slot_note, "text", "note");
    kit_data_number(&engine, "/level", 0);
    jui_engine_frame(&engine);
}

static int32_t level(void) {
    jui_frame_enter(&engine);
    return sdk_number(kit_node_of(&engine, slot_level), jui_basic_slider_value);
}

static void a_drag_on_a_slider_moves_its_value(ctest_t *test) {
    level_screen();
    kit_pointer(&engine, records_pointer_down, start_x, row_y);
    jui_engine_frame(&engine);
    int32_t pressed = level();
    kit_pointer(&engine, records_pointer_move, far_x, below_y);
    jui_engine_frame(&engine);
    CHECK(test, level() > pressed);
    CHECK(test, engine.capture.active);
    kit_pointer(&engine, records_pointer_up, far_x, below_y);
    jui_engine_frame(&engine);
    int32_t released = level();
    CHECK(test, !engine.capture.active);
    kit_pointer(&engine, records_pointer_move, start_x, row_y);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)level(), (uint64_t)released);
}

static void a_press_outside_any_area_captures_nothing(ctest_t *test) {
    level_screen();
    kit_pointer(&engine, records_pointer_down, start_x, below_y);
    CHECK(test, !engine.capture.active);
    kit_pointer(&engine, records_pointer_up, start_x, below_y);
}

CTEST_SUITE("drag",
            { "a_drag_on_a_slider_moves_its_value", a_drag_on_a_slider_moves_its_value },
            { "a_press_outside_any_area_captures_nothing", a_press_outside_any_area_captures_nothing })
