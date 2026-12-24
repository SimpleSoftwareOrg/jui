#include <stdio.h>
#include <string.h>

#include "core/frame/scroll.h"
#include "core/frame/window.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    total_rows = 100000,
    far_row = 99000,
    window_rows = 20,
    screen_width = 400,
    screen_height = 200,
    uneven_rows = 60,
    offsets = 300,
    rest_us = 100000,
    step_us = 16000,
    steps = 20,
    step_rows = 1000
};

static JuiEngine engine;
static char path[48];
static const char range_name[] = "jui.visibleRange";

static void rows_screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, screen_width, screen_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_component(&engine, slot_item, "item", "Text");
    kit_bound(&engine, slot_item, "text", "name");
    kit_data_length(&engine, "/rows", total_rows);
}

static void send_window(uint32_t first, uint32_t count) {
    kit_data_length(&engine, "/rows", total_rows);
    for (uint32_t i = first; i < first + count; i++) {
        snprintf(path, sizeof path, "/rows/%u/name", i);
        kit_data_text(&engine, path, "Row");
    }
}

static uint32_t ranges_sent(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t found = 0;
    for (uint32_t i = 0; i + sizeof range_name - 1 <= outbox.length; i++) {
        found += memcmp(outbox.bytes + i, range_name, sizeof range_name - 1) == 0 ? 1 : 0;
    }
    return found;
}

static bool find_text(const char *text) {
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        if (draw->kind == jui_draw_text && kit_text_is(jui_engine_draw_text(&engine, draw), text)) {
            return true;
        }
    }
    return false;
}

static uint32_t first_item(void) {
    uint32_t list = kit_node_of(&engine, slot_root);
    return engine.frame.index[engine.frame.first[list]];
}

static void scroll_to_offset(uint32_t offset) {
    jui_frame_scroll_to(&engine, kit_node_of(&engine, slot_root), offset);
}

static void scroll_to(uint32_t row) {
    uint32_t list = kit_node_of(&engine, slot_root);
    jui_frame_scroll_to(&engine, list, row * kit_item_step(&engine, list));
}

static void declared_array_has_its_length(ctest_t *test) {
    rows_screen();
    JuiBytes rows = {(const uint8_t *)"/rows", 5};
    uint32_t array = jui_data_find(&engine.data, jui_data_root(&engine.data, kit_surface), rows);
    CHECK_EQ_U64(test, jui_data_count(&engine.data, array), total_rows);
    CHECK_EQ_U64(test, jui_data_declared(&engine.data, array), total_rows);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/rows/99999/name", "Last"), jui_apply_ok);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/rows/100000/name", "Past"), jui_apply_data);
    kit_data_container(&engine, "/plain", records_value_array);
    CHECK_EQ_U64(test, kit_data_text(&engine, "/plain/10001", "Past"), jui_apply_data);
}

static void holes_in_view_ask_for_the_range(ctest_t *test) {
    rows_screen();
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
    CHECK_EQ_U64(test, ranges_sent(), 1);
    CHECK_EQ_U64(test, jui_engine_action_digest(&engine, 0), engine.frame.digest);
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), 0);
    send_window(0, window_rows);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), 0);
}

static void far_window_keeps_memory_flat(ctest_t *test) {
    rows_screen();
    send_window(0, window_rows);
    jui_engine_frame(&engine);
    uint32_t nodes = jui_data_nodes_used(&engine.data);
    jui_engine_outbox_clear(&engine);
    scroll_to(far_row);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, first_item(), far_row);
    CHECK_EQ_U64(test, ranges_sent(), 1);
    send_window(far_row, window_rows);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, first_item(), far_row);
    CHECK_EQ_U64(test, jui_data_nodes_used(&engine.data), nodes);
    CHECK(test, engine.frame.nodes <= jui_list_window + 1);
    CHECK(test, find_text("Row"));
}

static bool row_in_view(uint32_t row) {
    JuiShift shift = jui_frame_content_shift(&engine.frame, row);
    int64_t left = (int64_t)sdk_left(engine.frame.point[row]) - shift.across;
    int64_t top = (int64_t)sdk_top(engine.frame.point[row]) - shift.down;
    bool across = left + sdk_width(engine.frame.size[row]) > 0 && left < screen_width;
    return across && top + sdk_height(engine.frame.size[row]) > 0 && top < screen_height;
}

static JuiVisibleRange rows_in_view(void) {
    const JuiFrame *frame = &engine.frame;
    uint32_t list = kit_node_of(&engine, slot_root);
    JuiVisibleRange range = {.node = list};
    for (uint32_t row = frame->first[list]; row < frame->first[list] + frame->count[list]; row++) {
        bool seen = row_in_view(row);
        range.first = seen && range.count == 0 ? frame->index[row] : range.first;
        range.count += seen ? 1 : 0;
    }
    return range;
}

static void pass(uint64_t elapsed) {
    kit_tick(&engine, engine.clock + elapsed);
    jui_engine_frame(&engine);
}

static void check_every_offset(ctest_t *test) {
    uint32_t most = 0;
    uint32_t least = UINT32_MAX;
    for (uint32_t offset = 0; offset < offsets; offset++) {
        scroll_to_offset(offset);
        jui_engine_frame(&engine);
        pass(rest_us);
        jui_engine_outbox_clear(&engine);
        JuiVisibleRange range = rows_in_view();
        CHECK_EQ_U64(test, engine.windows[0].first, range.first);
        CHECK_EQ_U64(test, engine.windows[0].count, range.count);
        most = range.count > most ? range.count : most;
        least = range.count < least ? range.count : least;
    }
    CHECK(test, most > least);
}

static void drag_far(void) {
    for (uint32_t step = 1; step <= steps; step++) {
        scroll_to(step * step_rows);
        pass(step_us);
    }
}

static void a_drag_asks_one_question_and_one_at_rest(ctest_t *test) {
    rows_screen();
    send_window(0, window_rows);
    pass(step_us);
    CHECK_EQ_U64(test, ranges_sent(), 0);
    drag_far();
    CHECK_EQ_U64(test, ranges_sent(), 1);
    CHECK_EQ_U64(test, engine.windows[0].first, step_rows);
    CHECK(test, jui_engine_wake_at(&engine) <= engine.clock + rest_us);
    pass(rest_us - 1);
    CHECK_EQ_U64(test, ranges_sent(), 1);
    pass(1);
    CHECK_EQ_U64(test, ranges_sent(), 2);
    CHECK_EQ_U64(test, engine.windows[0].first, steps * step_rows);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    pass(rest_us);
    CHECK_EQ_U64(test, ranges_sent(), 2);
}

static void an_agent_that_never_answers_is_asked_at_each_rest(ctest_t *test) {
    rows_screen();
    pass(step_us);
    for (uint32_t rest = 1; rest <= steps; rest++) {
        scroll_to(rest * step_rows);
        pass(step_us);
        pass(rest_us);
        CHECK_EQ_U64(test, ranges_sent(), rest + 1);
        CHECK_EQ_U64(test, engine.windows[0].first, rest * step_rows);
        CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
    }
}

static void an_answer_lets_the_next_question_go(ctest_t *test) {
    rows_screen();
    pass(step_us);
    scroll_to(step_rows);
    pass(step_us);
    CHECK_EQ_U64(test, ranges_sent(), 1);
    send_window(0, window_rows);
    pass(step_us);
    CHECK_EQ_U64(test, ranges_sent(), 2);
    CHECK_EQ_U64(test, engine.windows[0].first, step_rows);
    pass(rest_us);
    CHECK_EQ_U64(test, ranges_sent(), 2);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), UINT64_MAX);
}

static uint32_t grey_lines(void) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.draw_count; i++) {
        const JuiDraw *draw = &engine.frame.draws[i];
        found += draw->kind == jui_draw_rect && draw->style == sdk_box_placeholder ? 1 : 0;
    }
    return found;
}

static uint32_t busy_rows(void) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < engine.frame.a11y_count; i++) {
        found += (engine.frame.a11y[i].flags & sdk_a11y_busy) != 0 ? 1 : 0;
    }
    return found;
}

static void a_missing_row_is_a_grey_line_without_its_button(ctest_t *test) {
    rows_screen();
    kit_component(&engine, slot_item, "item", "Button");
    kit_child_at(&engine, slot_item, "child", slot_item + 1);
    kit_component(&engine, slot_item + 1, "label", "Text");
    kit_text(&engine, slot_item + 1, "text", "Open");
    send_window(0, 2);
    pass(step_us);
    CHECK_EQ_U64(test, grey_lines(), rows_in_view().count - 2);
    CHECK_EQ_U64(test, busy_rows(), engine.frame.count[kit_node_of(&engine, slot_root)] - 2);
    CHECK(test, find_text("Open"));
    scroll_to(far_row);
    pass(step_us);
    CHECK_EQ_U64(test, grey_lines(), rows_in_view().count);
    CHECK(test, !find_text("Open"));
    send_window(far_row, window_rows);
    pass(step_us);
    CHECK_EQ_U64(test, grey_lines(), 0);
    CHECK_EQ_U64(test, busy_rows(), engine.frame.count[kit_node_of(&engine, slot_root)] - window_rows);
    CHECK(test, find_text("Open"));
}

static void a_row_that_shows_at_the_bottom_is_asked_for(ctest_t *test) {
    rows_screen();
    jui_engine_frame(&engine);
    check_every_offset(test);
}

static void a_sideways_list_asks_for_its_last_item_in_view(ctest_t *test) {
    rows_screen();
    kit_text(&engine, slot_root, "direction", "horizontal");
    kit_component(&engine, slot_item, "item", "Button");
    kit_child_at(&engine, slot_item, "child", slot_item + 1);
    kit_component(&engine, slot_item + 1, "label", "Text");
    kit_text(&engine, slot_item + 1, "text", "Open");
    jui_engine_frame(&engine);
    check_every_offset(test);
}

static void rows_of_uneven_height_are_asked_for(ctest_t *test) {
    rows_screen();
    for (uint32_t row = 0; row < uneven_rows; row += 3) {
        snprintf(path, sizeof path, "/rows/%u/name", row);
        kit_data_text(&engine, path, row % 2 == 0 ? "One line" : "A name of so many words that it takes two or three lines at this width");
    }
    jui_engine_frame(&engine);
    check_every_offset(test);
}

static void nested_children_carry_their_item(ctest_t *test) {
    static const uint32_t cells[] = {slot_item + 1};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 200);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_component(&engine, slot_item, "item", "Row");
    kit_children(&engine, slot_item, cells, 1);
    kit_component(&engine, slot_item + 1, "cell", "Text");
    kit_bound(&engine, slot_item + 1, "text", "name");
    send_window(0, 3);
    jui_engine_frame(&engine);
    uint32_t list = kit_node_of(&engine, slot_root);
    for (uint32_t i = 0; i < 3; i++) {
        uint32_t row = engine.frame.first[list] + i;
        CHECK_EQ_U64(test, engine.frame.index[engine.frame.first[row]], i);
    }
}

static void groups_screen(uint32_t groups, uint32_t height) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/groups");
    kit_component(&engine, slot_item, "rows", "List");
    kit_template(&engine, slot_item, slot_item + 1, "rows");
    kit_component(&engine, slot_item + 1, "row", "Text");
    kit_bound(&engine, slot_item + 1, "text", "name");
    for (uint32_t i = 0; i < groups; i++) {
        snprintf(path, sizeof path, "/groups/%u/rows", i);
        kit_data_length(&engine, path, 1);
    }
}

static bool asked_for(uint32_t group) {
    char wanted[48];
    uint32_t length = (uint32_t)snprintf(wanted, sizeof wanted, "/groups/%u/rows", group);
    JuiBytes outbox = jui_engine_outbox(&engine);
    bool found = false;
    for (uint32_t i = 0; i + length <= outbox.length; i++) {
        found = found || memcmp(outbox.bytes + i, wanted, length) == 0;
    }
    return found;
}

static void every_item_asks_for_its_rows_once(ctest_t *test) {
    groups_screen(2, 400);
    kit_data_length(&engine, "/groups/1/rows", 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), 2);
    CHECK(test, asked_for(0) && asked_for(1));
    jui_engine_outbox_clear(&engine);
    for (uint32_t i = 0; i < 3; i++) {
        kit_pointer(&engine, records_pointer_move, 10 + i, 10);
        jui_engine_frame(&engine);
    }
    CHECK_EQ_U64(test, ranges_sent(), 0);
}

static void more_lists_than_reports_take_turns(ctest_t *test) {
    enum { groups = jui_window_cap + 2 };
    groups_screen(groups, 1000);
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), jui_window_cap);
    CHECK(test, !asked_for(jui_window_cap));
    jui_engine_outbox_clear(&engine);
    for (uint32_t i = 0; i < 2; i++) {
        snprintf(path, sizeof path, "/groups/%u/rows/0/name", i);
        kit_data_text(&engine, path, "Row");
    }
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, jui_engine_wake_at(&engine), engine.clock + 1);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), 2);
    CHECK(test, asked_for(jui_window_cap) && asked_for(jui_window_cap + 1));
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, ranges_sent(), 0);
}

static void scratch_screen(const SdkPackage *package) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_component(&engine, slot_root, "root", "Text");
    jui_engine_frame(&engine);
    jui_frame_enter(&engine);
    sdk_scratch_clear();
    (void)sdk_scratch_put('x');
    engine.packages[0] = package;
    engine.call_package = package;
}

static void engine_init_clears_package_window(ctest_t *test) {
    static const SdkPackage package = {0};
    uint8_t buffer[16];
    SdkTextSpan span = {buffer, sizeof buffer, 0};
    scratch_screen(&package);
    uint32_t node = kit_node_of(&engine, slot_root);
    jui_frame_package_window(&engine, &package, (uintptr_t)&span, (uintptr_t)&span + sizeof span);
    CHECK_EQ_U64(test, sdk_text_copy(node, sdk_ref_scratch, &span), 0);
    scratch_screen(&package);
    node = kit_node_of(&engine, slot_root);
    CHECK_EQ_U64(test, sdk_text_copy(node, sdk_ref_scratch, &span), 1);
    jui_frame_package_windows_clear();
}

CTEST_SUITE("window",
           { "a_missing_row_is_a_grey_line_without_its_button", a_missing_row_is_a_grey_line_without_its_button },
           { "a_drag_asks_one_question_and_one_at_rest", a_drag_asks_one_question_and_one_at_rest },
           { "an_agent_that_never_answers_is_asked_at_each_rest", an_agent_that_never_answers_is_asked_at_each_rest },
           { "an_answer_lets_the_next_question_go", an_answer_lets_the_next_question_go },
           { "engine_init_clears_package_window", engine_init_clears_package_window },
           { "every_item_asks_for_its_rows_once", every_item_asks_for_its_rows_once },
           { "more_lists_than_reports_take_turns", more_lists_than_reports_take_turns },
           { "nested_children_carry_their_item", nested_children_carry_their_item },
           { "declared_array_has_its_length", declared_array_has_its_length },
           { "holes_in_view_ask_for_the_range", holes_in_view_ask_for_the_range },
           { "a_row_that_shows_at_the_bottom_is_asked_for", a_row_that_shows_at_the_bottom_is_asked_for },
           { "a_sideways_list_asks_for_its_last_item_in_view", a_sideways_list_asks_for_its_last_item_in_view },
           { "rows_of_uneven_height_are_asked_for", rows_of_uneven_height_are_asked_for },
           { "far_window_keeps_memory_flat", far_window_keeps_memory_flat })
