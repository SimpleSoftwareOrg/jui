#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_list,
    slot_across,
    slot_level,
    slot_note,
    slot_modal,
    slot_open,
    slot_content,
    lines = 40,
    list_x = 60,
    upright = jui_way_up | jui_way_down,
    sideways = jui_way_left | jui_way_right,
    step_us = 16000,
    way_px = 24,
    far = 100000
};

static JuiEngine engine;
static uint64_t now;

static void component(uint32_t slot, const char *name, const char *type) {
    kit_component(&engine, slot, name, type);
}

static void lists(void) {
    static uint32_t notes[lines];
    for (uint32_t i = 0; i < lines; i++) {
        notes[i] = slot_note;
    }
    component(slot_list, "list", "List");
    kit_number(&engine, slot_list, "weight", 1);
    kit_children(&engine, slot_list, notes, lines);
    component(slot_across, "across", "List");
    kit_text(&engine, slot_across, "direction", "horizontal");
    kit_children(&engine, slot_across, notes, lines);
}

static void screen(const uint32_t *children, uint32_t count) {
    jui_engine_init(&engine);
    now = step_us;
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    component(slot_root, "root", "Column");
    kit_children(&engine, slot_root, children, count);
    lists();
    component(slot_note, "note", "Text");
    kit_text(&engine, slot_note, "text", "note");
    component(slot_level, "level", "Slider");
    kit_number(&engine, slot_level, "max", 100);
    kit_bound(&engine, slot_level, "value", "/level");
    component(slot_modal, "modal", "Modal");
    kit_child_at(&engine, slot_modal, "trigger", slot_open);
    kit_child_at(&engine, slot_modal, "content", slot_content);
    component(slot_open, "open", "Text");
    kit_text(&engine, slot_open, "text", "Open");
    component(slot_content, "content", "Text");
    kit_text(&engine, slot_content, "text", "Inside");
    jui_engine_frame(&engine);
}

static void whole(void) {
    static const uint32_t children[] = {slot_note, slot_level, slot_across, slot_modal, slot_list};
    screen(children, 5);
}

static uint32_t row_of(uint32_t slot) {
    uint32_t node = kit_node_of(&engine, slot);
    return sdk_top(engine.frame.point[node]) + sdk_height(engine.frame.size[node]) / 2;
}

static uint32_t ways(void) {
    jui_engine_frame(&engine);
    return jui_engine_ways(&engine);
}

static uint32_t over(uint32_t slot) {
    kit_pointer(&engine, records_pointer_move, list_x, row_of(slot));
    return ways();
}

static uint32_t finger(uint32_t phase, uint32_t left, uint32_t top) {
    kit_touch_at(&engine, phase, (KitPlace){left, top, now += step_us});
    return ways();
}

static void a_mouse_hears_what_lies_under_it(ctest_t *test) {
    whole();
    CHECK_EQ_U64(test, over(slot_note), 0);
    CHECK_EQ_U64(test, over(slot_level), 0);
    CHECK_EQ_U64(test, over(slot_list), jui_way_down);
    CHECK_EQ_U64(test, over(slot_across), jui_way_right);
}

static void a_list_opens_and_closes_its_ways(ctest_t *test) {
    whole();
    uint32_t top = row_of(slot_list);
    CHECK_EQ_U64(test, over(slot_list), jui_way_down);
    kit_scroll(&engine, list_x, top, 30);
    CHECK_EQ_U64(test, ways(), upright);
    kit_scroll(&engine, list_x, top, far);
    CHECK_EQ_U64(test, ways(), jui_way_up);
    kit_scroll(&engine, list_x, top, -far);
    CHECK_EQ_U64(test, ways(), jui_way_down);
}

static void nothing_to_scroll_has_no_way(ctest_t *test) {
    static const uint32_t note[] = {slot_note};
    screen(note, 1);
    CHECK_EQ_U64(test, ways(), 0);
    CHECK_EQ_U64(test, over(slot_note), 0);
    CHECK_EQ_U64(test, finger(records_pointer_down, list_x, row_of(slot_note)), 0);
}

static void without_a_pointer_the_whole_canvas_counts(ctest_t *test) {
    whole();
    CHECK_EQ_U64(test, ways(), jui_way_down | sideways);
    CHECK_EQ_U64(test, over(slot_note), 0);
    kit_pointer(&engine, records_pointer_cancel, 0, 0);
    CHECK_EQ_U64(test, ways(), jui_way_down | sideways);
}

static void a_finger_hears_the_place_it_came_down_on(ctest_t *test) {
    whole();
    uint32_t top = row_of(slot_list);
    CHECK_EQ_U64(test, finger(records_pointer_down, list_x, top), jui_way_down);
    CHECK_EQ_U64(test, finger(records_pointer_move, list_x, top + way_px), jui_way_down);
    CHECK_EQ_U64(test, finger(records_pointer_up, list_x, top + way_px), jui_way_down | sideways);
    CHECK_EQ_U64(test, finger(records_pointer_down, list_x, top), jui_way_down);
    CHECK_EQ_U64(test, finger(records_pointer_move, list_x, top - way_px), jui_ways_all);
}

static void a_slider_takes_a_finger_across(ctest_t *test) {
    whole();
    uint32_t top = row_of(slot_level);
    CHECK_EQ_U64(test, finger(records_pointer_down, list_x, top), sideways);
    CHECK_EQ_U64(test, finger(records_pointer_move, list_x + way_px, top), jui_ways_all);
    CHECK_EQ_U64(test, finger(records_pointer_move, list_x + way_px, top + way_px), jui_ways_all);
}

static void behind_a_dialog_nothing_moves(ctest_t *test) {
    whole();
    kit_click(&engine, list_x, row_of(slot_modal));
    CHECK_EQ_U64(test, over(slot_list), 0);
    kit_pointer(&engine, records_pointer_cancel, 0, 0);
    CHECK_EQ_U64(test, ways(), 0);
}

static void a_canvas_that_is_the_page_keeps_every_way(ctest_t *test) {
    static const uint32_t note[] = {slot_note};
    screen(note, 1);
    engine.viewport_record.device |= records_device_window;
    CHECK_EQ_U64(test, over(slot_note), jui_ways_all);
}

CTEST_SUITE("ways",
            { "a_mouse_hears_what_lies_under_it", a_mouse_hears_what_lies_under_it },
            { "a_list_opens_and_closes_its_ways", a_list_opens_and_closes_its_ways },
            { "nothing_to_scroll_has_no_way", nothing_to_scroll_has_no_way },
            { "without_a_pointer_the_whole_canvas_counts", without_a_pointer_the_whole_canvas_counts },
            { "a_finger_hears_the_place_it_came_down_on", a_finger_hears_the_place_it_came_down_on },
            { "a_slider_takes_a_finger_across", a_slider_takes_a_finger_across },
            { "behind_a_dialog_nothing_moves", behind_a_dialog_nothing_moves },
            { "a_canvas_that_is_the_page_keeps_every_way", a_canvas_that_is_the_page_keeps_every_way })
