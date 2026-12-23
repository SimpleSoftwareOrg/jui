#include <string.h>

#include "ctest/ctest.h"
#include "tools/scenario/invariants/invariants.h"

enum {
    root_node = 0,
    item_node = 1,
    opener_node = 2,
    next_node = 3,
    node_count = 4,
    side = 40,
    view_side = 200,
    item_row = 7,
    opener_row = 9,
    next_row = 10,
    first_digest = 11,
    second_digest = 12,
    second = 1000000,
    long_wait = 5
};

static JuiEngine engine;
static Invariants checks;

static void fresh(void) {
    jui_engine_init(&engine);
    invariants_start(&checks, 0);
    JuiFrame *frame = &engine.frame;
    frame->nodes = node_count;
    engine.viewport = sdk_size(view_side, view_side);
    for (uint32_t node = 0; node < node_count; node++) {
        frame->row[node] = jui_row_none;
        frame->item[node] = jui_row_none;
        frame->parent[node] = node == root_node ? jui_row_none : root_node;
        frame->point[node] = sdk_point(0, node * side);
        frame->size[node] = sdk_size(side, side);
    }
    frame->row[item_node] = item_row;
    frame->row[opener_node] = opener_row;
    frame->row[next_node] = next_row;
    frame->editor_node = jui_row_none;
}

static void item_flags(uint32_t flags) {
    JuiFrame *frame = &engine.frame;
    frame->a11y_count = 0;
    JuiA11y *added = &frame->a11y[frame->a11y_count++];
    memset(added, 0, sizeof *added);
    added->node = item_node;
    added->role = sdk_role_listitem;
    added->flags = flags | sdk_a11y_has_selected;
    added->text_length = 1;
}

static void pointer(uint32_t phase, uint64_t time) {
    RecordsPointer record;
    memset(&record, 0, sizeof record);
    record.header.length = sizeof record;
    record.header.kind = records_kind_pointer;
    record.time = time;
    record.phase = phase;
    JuiBytes bytes = {(const uint8_t *)&record, sizeof record};
    invariants_note(&checks, bytes);
}

static void tick(uint64_t time) {
    RecordsFrame record;
    memset(&record, 0, sizeof record);
    record.header.length = sizeof record;
    record.header.kind = records_kind_frame;
    record.time = time;
    JuiBytes bytes = {(const uint8_t *)&record, sizeof record};
    invariants_note(&checks, bytes);
}

static void key_down(uint32_t code) {
    RecordsKey record;
    memset(&record, 0, sizeof record);
    record.header.length = sizeof record;
    record.header.kind = records_kind_key;
    record.phase = records_key_down;
    record.code = code;
    JuiBytes bytes = {(const uint8_t *)&record, sizeof record};
    invariants_note(&checks, bytes);
}

static void focus_on(uint32_t node, uint32_t row) {
    JuiA11y *added = &engine.frame.a11y[engine.frame.a11y_count++];
    memset(added, 0, sizeof *added);
    added->node = node;
    added->role = sdk_role_button;
    added->text_length = 1;
    engine.focus.row = row;
}

static bool broke(const char *rule) {
    uint32_t found = invariants_frame(&checks, &engine);
    for (uint32_t i = 0; i < found; i++) {
        if (strcmp(checks.found[i].rule, rule) == 0) {
            return true;
        }
    }
    return false;
}

static void selection_flickers_within_a_gesture(ctest_t *test) {
    fresh();
    item_flags(0);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_down, 1);
    item_flags(sdk_a11y_selected);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_move, 2);
    item_flags(0);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_up, 3);
    item_flags(sdk_a11y_selected);
    CHECK(test, broke("gesture_monotone"));
    CHECK_EQ_U64(test, checks.found[0].detail, 1);
}

static void selection_may_change_between_gestures(ctest_t *test) {
    fresh();
    item_flags(0);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_down, 1);
    item_flags(sdk_a11y_selected);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_up, 2);
    item_flags(sdk_a11y_selected);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_down, 3);
    item_flags(0);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_up, 4);
    item_flags(0);
    CHECK(test, !broke("gesture_monotone"));
    pointer(records_pointer_down, 5);
    item_flags(sdk_a11y_selected);
    CHECK(test, !broke("gesture_monotone"));
}

static void frame_changes_with_nothing_new(ctest_t *test) {
    fresh();
    engine.frame.digest = first_digest;
    CHECK(test, !broke("no_ghost_frame"));
    engine.frame.digest = second_digest;
    CHECK(test, broke("no_ghost_frame"));
    fresh();
    engine.frame.digest = first_digest;
    CHECK(test, !broke("no_ghost_frame"));
    tick(1);
    engine.frame.digest = second_digest;
    CHECK(test, !broke("no_ghost_frame"));
    engine.wake_at = 1;
    engine.frame.digest = first_digest;
    CHECK(test, !broke("no_ghost_frame"));
}

static void typing_without_a_change_on_screen(ctest_t *test) {
    static const uint8_t path[] = "/name";
    static const uint8_t text[] = "Ana";
    fresh();
    CHECK(test, jui_data_open(&engine.data, 0) == jui_data_ok);
    engine.frame.digest = first_digest;
    CHECK(test, !broke("input_reflected"));
    pointer(records_pointer_down, 1);
    JuiScalar value = {jui_kind_string, false, {0, 0}, {text, sizeof text - 1}};
    JuiBytes written = {path, sizeof path - 1};
    CHECK(test, jui_data_put(&engine.data, 0, written, &value) == jui_data_ok);
    CHECK(test, broke("input_reflected"));
    CHECK_EQ_U64(test, checks.found[0].detail, 1);
}

static void send_action(void) {
    RecordsHeader header;
    memset(&header, 0, sizeof header);
    header.length = sizeof header;
    header.kind = records_kind_action;
    header.sequence = 1;
    memcpy(engine.outbox, &header, sizeof header);
    engine.writer.used = sizeof header;
}

static void action_without_a_change_on_screen(ctest_t *test) {
    fresh();
    engine.frame.digest = first_digest;
    CHECK(test, !broke("input_reflected"));
    pointer(records_pointer_down, 1);
    CHECK(test, !broke("input_reflected"));
    pointer(records_pointer_up, 2);
    send_action();
    CHECK(test, broke("input_reflected"));
    fresh();
    engine.frame.digest = first_digest;
    CHECK(test, !broke("input_reflected"));
    pointer(records_pointer_down, 1);
    pointer(records_pointer_up, 2);
    send_action();
    CHECK(test, !broke("input_reflected"));
}

static void animation_that_never_settles(ctest_t *test) {
    fresh();
    pointer(records_pointer_down, second);
    pointer(records_pointer_up, second);
    CHECK(test, !broke("settles"));
    engine.wake_at = 1;
    tick(second * 4);
    CHECK(test, !broke("settles"));
    tick(second * (long_wait + 1));
    CHECK(test, broke("settles"));
    CHECK_EQ_U64(test, checks.found[0].detail, long_wait);
}

static void focus_left_in_a_closed_overlay(ctest_t *test) {
    fresh();
    engine.frame.targets[engine.frame.target_count++].node = item_node;
    engine.frame.targets[engine.frame.target_count++].node = opener_node;
    JuiScope scope = {item_row, jui_row_none, opener_row, jui_row_none, 0};
    engine.scopes[engine.scope_count++] = scope;
    item_flags(0);
    engine.focus.row = item_row;
    CHECK(test, !broke("focus_return"));
    engine.scope_count = 0;
    engine.frame.target_count = 0;
    engine.frame.targets[engine.frame.target_count++].node = opener_node;
    engine.frame.row[item_node] = jui_row_none;
    CHECK(test, broke("focus_return"));
    fresh();
    engine.frame.targets[engine.frame.target_count++].node = item_node;
    engine.frame.targets[engine.frame.target_count++].node = opener_node;
    engine.scopes[engine.scope_count++] = scope;
    item_flags(0);
    engine.focus.row = item_row;
    CHECK(test, !broke("focus_return"));
    engine.scope_count = 0;
    engine.focus.row = opener_row;
    CHECK(test, !broke("focus_return"));
}

static void open_scope_with_focus(void) {
    fresh();
    engine.frame.targets[engine.frame.target_count++].node = item_node;
    engine.frame.targets[engine.frame.target_count++].node = opener_node;
    JuiScope scope = {item_row, jui_row_none, opener_row, jui_row_none, 0};
    engine.scopes[engine.scope_count++] = scope;
    item_flags(0);
    engine.focus.row = item_row;
}

static void close_scope(void) {
    engine.scope_count = 0;
    engine.frame.target_count = 0;
    engine.frame.targets[engine.frame.target_count++].node = opener_node;
    engine.frame.targets[engine.frame.target_count++].node = next_node;
    engine.frame.row[item_node] = jui_row_none;
}

static void tab_out_of_a_closed_overlay(ctest_t *test) {
    open_scope_with_focus();
    CHECK(test, !broke("focus_return"));
    key_down(records_key_named_base + records_named_tab);
    close_scope();
    focus_on(next_node, next_row);
    CHECK(test, !broke("focus_return"));
    open_scope_with_focus();
    CHECK(test, !broke("focus_return"));
    key_down(records_key_named_base + records_named_tab);
    close_scope();
    engine.focus.row = jui_row_none;
    CHECK(test, broke("focus_return"));
    open_scope_with_focus();
    CHECK(test, !broke("focus_return"));
    key_down(records_key_named_base + records_named_escape);
    close_scope();
    focus_on(next_node, next_row);
    CHECK(test, broke("focus_return"));
}

CTEST_SUITE("timeline",
            { "selection_flickers_within_a_gesture", selection_flickers_within_a_gesture },
            { "selection_may_change_between_gestures", selection_may_change_between_gestures },
            { "frame_changes_with_nothing_new", frame_changes_with_nothing_new },
            { "typing_without_a_change_on_screen", typing_without_a_change_on_screen },
            { "action_without_a_change_on_screen", action_without_a_change_on_screen },
            { "animation_that_never_settles", animation_that_never_settles },
            { "focus_left_in_a_closed_overlay", focus_left_in_a_closed_overlay },
            { "tab_out_of_a_closed_overlay", tab_out_of_a_closed_overlay })
