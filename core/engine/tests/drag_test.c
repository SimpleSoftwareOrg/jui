#include <stdio.h>

#include "core/components/basic/basic.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_level,
    slot_note,
    slot_across,
    start_x = 20,
    far_x = 380,
    row_y = 16,
    below_y = 200,
    low_y = 180,
    list_y = 50,
    step_us = 16000,
    held_us = 600000,
    lines = 30,
    moves = 6,
    short_way = 24,
    long_way = 60,
    first_way = 15,
    far_way = 150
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
    CHECK(test, engine.press.captured);
    kit_pointer(&engine, records_pointer_up, far_x, below_y);
    jui_engine_frame(&engine);
    int32_t released = level();
    CHECK(test, !engine.press.captured);
    kit_pointer(&engine, records_pointer_move, start_x, row_y);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, (uint64_t)level(), (uint64_t)released);
}

static void a_press_outside_any_area_captures_nothing(ctest_t *test) {
    level_screen();
    kit_pointer(&engine, records_pointer_down, start_x, below_y);
    CHECK(test, !engine.press.captured);
    kit_pointer(&engine, records_pointer_up, start_x, below_y);
}

static uint64_t now;

static void finger(uint32_t phase, uint32_t left, uint32_t top) {
    kit_touch_at(&engine, phase, (KitPlace){left, top, now += step_us});
    jui_engine_frame(&engine);
}

static void page_screen(void) {
    static uint32_t children[lines + 1];
    level_screen();
    children[0] = slot_level;
    for (uint32_t i = 1; i <= lines; i++) {
        children[i] = slot_note;
    }
    kit_component(&engine, slot_root, "root", "List");
    kit_children(&engine, slot_root, children, lines + 1);
    kit_data_number(&engine, "/level", 10);
    now = step_us;
    jui_engine_frame(&engine);
}

static uint32_t passed(void) {
    return jui_frame_scrolled(&engine, 0);
}

static void swipe(uint32_t left, uint32_t top, SdkPoint back) {
    finger(records_pointer_down, left, top);
    for (uint32_t i = 1; i <= moves; i++) {
        finger(records_pointer_move, left - sdk_left(back) * i / moves, top - sdk_top(back) * i / moves);
    }
}

static void a_finger_up_from_a_slider_scrolls_the_page(ctest_t *test) {
    page_screen();
    swipe(200, 30, sdk_point(short_way - 1, short_way));
    CHECK_EQ_U64(test, (uint64_t)level(), 10);
    CHECK_EQ_U64(test, passed(), short_way);
    finger(records_pointer_move, 20, 0);
    CHECK_EQ_U64(test, (uint64_t)level(), 10);
}

static void a_finger_along_a_slider_moves_its_value(ctest_t *test) {
    page_screen();
    swipe(200, row_y, sdk_point(long_way, 0));
    int32_t lower = level();
    CHECK(test, lower > 10 && lower < 50);
    CHECK_EQ_U64(test, passed(), 0);
    finger(records_pointer_move, far_x, below_y);
    CHECK(test, level() > lower);
    CHECK_EQ_U64(test, passed(), 0);
    finger(records_pointer_up, far_x, below_y);
    CHECK(test, !engine.press.captured);
}

static void sliders_screen(uint32_t scroll) {
    static char path[32];
    page_screen();
    kit_preferences(&engine, records_motion_full, scroll);
    kit_template(&engine, slot_root, slot_level, "/rows");
    for (uint32_t i = 0; i < lines; i++) {
        snprintf(path, sizeof path, "/rows/%u", i);
        kit_data_number(&engine, path, 0);
    }
    jui_engine_frame(&engine);
}

static void a_finger_that_stops_a_list_on_a_slider_leaves_its_value(ctest_t *test) {
    static const uint32_t profiles[] = {records_scroll_ios, records_scroll_android};
    for (uint32_t i = 0; i < 4; i++) {
        sliders_screen(profiles[i % 2]);
        swipe(200, far_way, sdk_point(0, far_way / 2));
        finger(records_pointer_up, 200, far_way / 2);
        CHECK(test, jui_engine_gliding(&engine));
        finger(records_pointer_down, 200, far_way);
        uint32_t caught = passed();
        now += i < 2 ? 0 : held_us;
        kit_tick(&engine, now);
        finger(records_pointer_move, 200 + long_way, far_way);
        CHECK(test, !engine.press.captured);
        finger(records_pointer_up, 200 + long_way, far_way);
        CHECK_EQ_U64(test, (uint64_t)level(), 10);
        CHECK(test, !jui_engine_gliding(&engine));
        CHECK_EQ_U64(test, passed(), caught);
        now += held_us;
        swipe(200, far_way, sdk_point(long_way, 0));
        CHECK(test, engine.press.captured);
        CHECK(test, level() > 10);
    }
}

static void list_screen(void) {
    static uint32_t across[lines];
    page_screen();
    uint32_t children[lines + 2];
    children[0] = slot_level;
    children[1] = slot_across;
    for (uint32_t i = 0; i < lines; i++) {
        across[i] = slot_note;
        children[i + 2] = slot_note;
    }
    kit_component(&engine, slot_across, "across", "List");
    kit_text(&engine, slot_across, "direction", "horizontal");
    kit_children(&engine, slot_across, across, lines);
    kit_children(&engine, slot_root, children, lines + 2);
    jui_engine_frame(&engine);
}

static uint32_t passed_across(void) {
    return jui_frame_scrolled(&engine, kit_node_of(&engine, slot_across));
}

static void the_first_way_of_a_finger_picks_the_list(ctest_t *test) {
    list_screen();
    swipe(200, list_y, sdk_point(short_way - 1, short_way));
    CHECK_EQ_U64(test, passed(), short_way);
    list_screen();
    swipe(200, list_y, sdk_point(short_way, short_way - 1));
    CHECK_EQ_U64(test, passed(), 0);
    CHECK_EQ_U64(test, passed_across(), short_way);
    finger(records_pointer_move, 200 - short_way, 0);
    CHECK_EQ_U64(test, passed(), 0);
}

static void turn(uint32_t top, SdkPoint first, SdkPoint then) {
    finger(records_pointer_down, 200, top);
    finger(records_pointer_move, 200 - sdk_left(first), top - sdk_top(first));
    finger(records_pointer_move, 200 - sdk_left(then), top - sdk_top(then));
}

static void a_page_moves_where_nothing_goes_across(ctest_t *test) {
    page_screen();
    turn(below_y, sdk_point(first_way, 0), sdk_point(first_way, far_way));
    CHECK_EQ_U64(test, passed(), far_way);
    page_screen();
    turn(below_y, sdk_point(short_way, short_way - 1), sdk_point(long_way, long_way - 1));
    CHECK_EQ_U64(test, passed(), long_way - 1);
    list_screen();
    turn(list_y, sdk_point(first_way, 0), sdk_point(first_way, list_y));
    CHECK_EQ_U64(test, passed(), 0);
    CHECK_EQ_U64(test, passed_across(), first_way);
}

static void a_list_across_moves_where_nothing_goes_down(ctest_t *test) {
    list_screen();
    uint32_t only[] = {slot_level, slot_across};
    kit_children(&engine, slot_root, only, 2);
    jui_engine_frame(&engine);
    turn(list_y, sdk_point(0, first_way), sdk_point(long_way, first_way));
    CHECK_EQ_U64(test, passed_across(), long_way);
}

static void a_slider_takes_a_finger_that_turns_where_nothing_scrolls(ctest_t *test) {
    level_screen();
    now = step_us;
    turn(row_y, sdk_point(0, first_way), sdk_point(long_way, first_way));
    CHECK(test, engine.press.captured);
    CHECK(test, level() > 0);
}

static void a_mouse_after_a_tap_drags_nothing(ctest_t *test) {
    page_screen();
    finger(records_pointer_down, 200, below_y);
    finger(records_pointer_up, 200, below_y);
    kit_pointer(&engine, records_pointer_move, 200, row_y);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, passed(), 0);
    CHECK(test, !engine.drag.dragging);
    CHECK_EQ_U64(test, sdk_hovered(kit_node_of(&engine, slot_level)), 1);
    finger(records_pointer_down, 200, below_y);
    finger(records_pointer_cancel, 200, below_y);
    kit_pointer(&engine, records_pointer_move, 100, row_y);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, passed(), 0);
    CHECK_EQ_U64(test, (uint64_t)level(), 10);
}

static void inner_screen(bool across, uint32_t scroll) {
    static const uint32_t children[] = {slot_note, slot_across, slot_note};
    list_screen();
    kit_children(&engine, slot_root, children, 3);
    kit_text(&engine, slot_across, "direction", across ? "horizontal" : "vertical");
    kit_text(&engine, slot_root, "direction", across ? "horizontal" : "vertical");
    kit_preferences(&engine, records_motion_full, scroll);
    jui_engine_frame(&engine);
}

static uint32_t left_over(uint32_t node) {
    const JuiScroll *scroll = jui_frame_scroll_of(&engine.frame, node);
    return scroll != 0 ? jui_scroll_limit(scroll) - scroll->offset : 0;
}

static void drag(bool across, uint32_t from, uint32_t onto) {
    finger(records_pointer_down, across ? from : low_y, across ? low_y : from);
    for (uint32_t i = 1; i <= moves; i++) {
        uint32_t place = (from * (moves - i) + onto * i) / moves;
        finger(records_pointer_move, across ? place : low_y, across ? low_y : place);
    }
    now += held_us;
    finger(records_pointer_move, across ? onto : low_y, across ? low_y : onto);
}

static void lift(void) {
    finger(records_pointer_up, low_y, low_y);
}

static void to_the_end(ctest_t *test, bool across) {
    for (uint32_t i = 0; i < moves && left_over(kit_node_of(&engine, slot_across)) > 0; i++) {
        drag(across, low_y, low_y - far_way);
        CHECK_EQ_U64(test, passed(), 0);
        lift();
    }
    CHECK_EQ_U64(test, left_over(kit_node_of(&engine, slot_across)), 0);
}

static void a_new_drag_at_the_end_of_a_list_moves_the_page(ctest_t *test) {
    for (uint32_t i = 0; i < 2; i++) {
        bool across = i > 0;
        inner_screen(across, records_scroll_android);
        to_the_end(test, across);
        uint32_t inner = passed_across();
        drag(across, low_y, low_y - short_way);
        CHECK_EQ_U64(test, passed(), short_way);
        CHECK_EQ_U64(test, passed_across(), inner);
        lift();
        drag(across, low_y - short_way, low_y);
        CHECK_EQ_U64(test, passed(), short_way);
        CHECK_EQ_U64(test, passed_across(), inner - short_way);
        lift();
    }
}

static void a_new_drag_at_the_start_of_a_list_moves_the_page_back(ctest_t *test) {
    inner_screen(false, records_scroll_android);
    kit_scroll(&engine, low_y, row_y, INT16_MAX);
    jui_engine_frame(&engine);
    uint32_t down = passed();
    CHECK(test, down > short_way && passed_across() == 0);
    drag(false, low_y - short_way, low_y);
    CHECK_EQ_U64(test, passed(), down - short_way);
    lift();
}

static void a_list_at_its_end_keeps_the_finger_when_nothing_else_moves(ctest_t *test) {
    inner_screen(false, records_scroll_ios);
    kit_scroll(&engine, low_y, low_y, INT16_MAX);
    jui_engine_frame(&engine);
    uint32_t node = kit_node_of(&engine, slot_across);
    CHECK_EQ_U64(test, left_over(node) + left_over(0), 0);
    drag(false, low_y, low_y - long_way);
    CHECK(test, engine.drag.over > 0);
    CHECK(test, jui_frame_stands(&engine.frame, node, engine.drag.place));
    lift();
}

static void a_finger_stops_the_page_over_a_list_across(ctest_t *test) {
    list_screen();
    swipe(200, 290, sdk_point(0, long_way));
    finger(records_pointer_up, 200, 290 - long_way);
    CHECK(test, engine.drag.gliding);
    kit_scroll(&engine, 200, 200, -INT16_MAX);
    jui_engine_frame(&engine);
    engine.drag.gliding = true;
    finger(records_pointer_down, 200, list_y);
    CHECK(test, !engine.drag.gliding);
    CHECK(test, !engine.press.armed);
    finger(records_pointer_up, 200, list_y);
}

static void a_tap_on_a_slider_sets_it_at_the_lift(ctest_t *test) {
    page_screen();
    finger(records_pointer_down, 200, row_y);
    CHECK_EQ_U64(test, (uint64_t)level(), 10);
    CHECK_EQ_U64(test, sdk_pressed(kit_node_of(&engine, slot_level)), 1);
    finger(records_pointer_up, 200, row_y);
    CHECK(test, level() > 40 && level() < 60);
}

static void a_slider_held_first_has_the_finger_every_way(ctest_t *test) {
    page_screen();
    finger(records_pointer_down, 200, row_y);
    now += held_us;
    finger(records_pointer_move, 200, row_y);
    CHECK(test, engine.press.captured);
    finger(records_pointer_move, far_x, low_y);
    CHECK(test, level() > 90);
    CHECK_EQ_U64(test, passed(), 0);
}

CTEST_SUITE("drag",
            { "a_finger_up_from_a_slider_scrolls_the_page", a_finger_up_from_a_slider_scrolls_the_page },
            { "a_finger_that_stops_a_list_on_a_slider_leaves_its_value", a_finger_that_stops_a_list_on_a_slider_leaves_its_value },
            { "a_finger_along_a_slider_moves_its_value", a_finger_along_a_slider_moves_its_value },
            { "the_first_way_of_a_finger_picks_the_list", the_first_way_of_a_finger_picks_the_list },
            { "a_mouse_after_a_tap_drags_nothing", a_mouse_after_a_tap_drags_nothing },
            { "a_page_moves_where_nothing_goes_across", a_page_moves_where_nothing_goes_across },
            { "a_list_across_moves_where_nothing_goes_down", a_list_across_moves_where_nothing_goes_down },
            { "a_slider_takes_a_finger_that_turns_where_nothing_scrolls", a_slider_takes_a_finger_that_turns_where_nothing_scrolls },
            { "a_new_drag_at_the_end_of_a_list_moves_the_page", a_new_drag_at_the_end_of_a_list_moves_the_page },
            { "a_new_drag_at_the_start_of_a_list_moves_the_page_back", a_new_drag_at_the_start_of_a_list_moves_the_page_back },
            { "a_list_at_its_end_keeps_the_finger_when_nothing_else_moves", a_list_at_its_end_keeps_the_finger_when_nothing_else_moves },
            { "a_finger_stops_the_page_over_a_list_across", a_finger_stops_the_page_over_a_list_across },
            { "a_tap_on_a_slider_sets_it_at_the_lift", a_tap_on_a_slider_sets_it_at_the_lift },
            { "a_slider_held_first_has_the_finger_every_way", a_slider_held_first_has_the_finger_every_way },
            { "a_drag_on_a_slider_moves_its_value", a_drag_on_a_slider_moves_its_value },
            { "a_press_outside_any_area_captures_nothing", a_press_outside_any_area_captures_nothing })
