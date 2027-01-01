#include <stdio.h>
#include <string.h>

#include "core/frame/scroll.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_item,
    slot_label,
    slot_wide,
    slot_groups,
    wide_groups = 10,
    wide_parts = 3,
    view_width = 300,
    view_height = 600,
    few = 3,
    many = 200,
    text_bytes = 32
};

static JuiEngine engine;
static JuiEngine live;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static char path[text_bytes];

static void name_item(uint32_t index, const char *identifier) {
    snprintf(path, sizeof path, "/rows/%u/id", index);
    kit_data_text(&engine, path, identifier);
}

static void number_item(uint32_t index, uint32_t identifier) {
    static char text[text_bytes];
    snprintf(text, sizeof text, "run-%u", identifier);
    name_item(index, text);
}

static void order(const uint32_t *identifiers, uint32_t count) {
    kit_data_length(&engine, "/rows", count);
    for (uint32_t i = 0; i < count; i++) {
        number_item(i, identifiers[i]);
    }
    jui_engine_frame(&engine);
}

static void screen(void) {
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, view_width, view_height);
    kit_component(&engine, slot_root, "root", "List");
    kit_template(&engine, slot_root, slot_item, "/rows");
    kit_component(&engine, slot_item, "item", "Button");
    kit_child_at(&engine, slot_item, "child", slot_label);
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Discard");
}

static uint32_t key_of(uint32_t index) {
    const JuiFrame *frame = &engine.frame;
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (frame->parent[node] == 0 && frame->index[node] == index) {
            return frame->item[node];
        }
    }
    return jui_row_none;
}

static uint32_t focused_index(void) {
    for (uint32_t i = 0; i < engine.frame.target_count; i++) {
        const JuiTarget *target = &engine.frame.targets[i];
        if (target->row == engine.focus.row && target->item == engine.focus.item) {
            return engine.frame.index[target->node];
        }
    }
    return jui_row_none;
}

static void focus(uint32_t index) {
    engine.focus.row = jui_component_row(&engine.tables, slot_item);
    engine.focus.item = key_of(index);
    jui_engine_frame(&engine);
}

static void the_key_goes_with_the_item(ctest_t *test) {
    static const uint32_t before[] = {1, 2, 3};
    static const uint32_t after[] = {3, 1, 2};
    screen();
    order(before, few);
    uint32_t first = key_of(0);
    uint32_t second = key_of(1);
    focus(0);
    order(after, few);
    CHECK_EQ_U64(test, key_of(1), first);
    CHECK_EQ_U64(test, key_of(2), second);
    CHECK_EQ_U64(test, focused_index(), 1);
}

static void nothing_has_the_focus_of_a_removed_item(ctest_t *test) {
    static const uint32_t before[] = {1, 2, 3};
    static const uint32_t after[] = {2, 3};
    screen();
    order(before, few);
    focus(0);
    order(after, few - 1);
    CHECK_EQ_U64(test, focused_index(), jui_row_none);
    CHECK_EQ_U64(test, engine.focus.list, jui_row_none);
}

static void two_items_with_one_id_have_two_keys(ctest_t *test) {
    static const uint32_t same[] = {7, 7, 7};
    screen();
    order(same, few);
    CHECK(test, key_of(0) != key_of(1));
    CHECK(test, key_of(1) != key_of(2));
    CHECK(test, key_of(0) != key_of(2));
}

static void a_double_far_above_counts_too(ctest_t *test) {
    static uint32_t rows[many];
    for (uint32_t i = 0; i < many; i++) {
        rows[i] = i;
    }
    rows[many - 1] = 0;
    screen();
    order(rows, many);
    uint32_t first = key_of(0);
    kit_scroll(&engine, 1, 1, UINT16_MAX);
    jui_engine_frame(&engine);
    CHECK(test, key_of(0) == jui_row_none);
    CHECK(test, key_of(many - 1) != jui_row_none);
    CHECK(test, key_of(many - 1) != first);
}

static void a_focused_item_far_away_is_found(ctest_t *test) {
    static uint32_t rows[many];
    for (uint32_t i = 0; i < many; i++) {
        rows[i] = i;
    }
    screen();
    order(rows, many);
    focus(0);
    rows[0] = many - 1;
    rows[many - 1] = 0;
    order(rows, many);
    CHECK_EQ_U64(test, focused_index(), many - 1);
    CHECK_EQ_U64(test, engine.focus.index, many - 1);
}

static void put_wide_item(void) {
    uint32_t groups[wide_groups];
    kit_component(&engine, slot_wide, "wide", "Column");
    for (uint32_t i = 0; i < wide_groups; i++) {
        char name[text_bytes];
        uint32_t parts[wide_parts] = {slot_label, i == wide_groups - 1 ? slot_item : slot_label, slot_label};
        groups[i] = slot_groups + i;
        snprintf(name, sizeof name, "group-%u", i);
        kit_component(&engine, groups[i], name, "Row");
        kit_children(&engine, groups[i], parts, wide_parts);
    }
    kit_children(&engine, slot_wide, groups, wide_groups);
    kit_template(&engine, slot_root, slot_wide, "/rows");
}

static void the_focus_deep_in_a_wide_item_keeps_it_built(ctest_t *test) {
    static uint32_t rows[many];
    for (uint32_t i = 0; i < many; i++) {
        rows[i] = i;
    }
    screen();
    put_wide_item();
    order(rows, many);
    focus(0);
    CHECK(test, focused_index() != jui_row_none);
    kit_scroll(&engine, 1, 1, UINT16_MAX);
    jui_engine_frame(&engine);
    CHECK(test, key_of(0) != jui_row_none);
}

static void the_search_for_the_focus_ends_in_an_item_that_holds_itself(ctest_t *test) {
    static const uint32_t rows[] = {1, 2, 3};
    static const uint32_t parts[] = {slot_label, slot_wide};
    screen();
    kit_component(&engine, slot_wide, "wide", "Column");
    kit_children(&engine, slot_wide, parts, 2);
    kit_template(&engine, slot_root, slot_wide, "/rows");
    order(rows, few);
    focus(0);
    CHECK_EQ_U64(test, focused_index(), jui_row_none);
    CHECK(test, key_of(0) != jui_row_none);
}

static void numbers_and_missing_ids(ctest_t *test) {
    screen();
    kit_data_length(&engine, "/rows", few);
    kit_data_number(&engine, "/rows/0/id", 11);
    kit_data_number(&engine, "/rows/1/id", 12);
    jui_engine_frame(&engine);
    uint32_t eleven = key_of(0);
    uint32_t without = key_of(2);
    CHECK(test, eleven != key_of(1));
    kit_data_number(&engine, "/rows/0/id", 12);
    kit_data_number(&engine, "/rows/1/id", 11);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, key_of(1), eleven);
    CHECK_EQ_U64(test, key_of(2), without);
}

static void kept_state_goes_with_the_item(ctest_t *test) {
    static const uint32_t before[] = {1, 2, 3};
    static const uint32_t after[] = {3, 1, 2};
    screen();
    kit_component(&engine, slot_item, "item", "CheckBox");
    order(before, few);
    uint32_t node = engine.frame.first[0] + 1;
    jui_frame_enter(&engine);
    sdk_set_state(node, 5);
    order(after, few);
    CHECK_EQ_U64(test, sdk_state(engine.frame.first[0] + 2), 5);
    CHECK_EQ_U64(test, sdk_state(engine.frame.first[0] + 1), 0);
}

static bool restore(JuiBytes log) {
    static JuiSnapshotState state;
    uint32_t offset = 0;
    if (jui_snapshot_find(log, &offset, &state) != jui_snapshot_ok) {
        return false;
    }
    JuiReplayEntry entry;
    bool applied = true;
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && applied) {
        applied = jui_snapshot_apply(&engine, &entry) == jui_snapshot_ok;
        more = entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry);
    }
    return applied;
}

static void counted(uint32_t count) {
    static uint32_t rows[many];
    for (uint32_t i = 0; i < count; i++) {
        rows[i] = i;
    }
    screen();
    order(rows, count);
}

static void a_replay_keeps_the_focused_item_built(ctest_t *test) {
    counted(many);
    focus(1);
    kit_scroll(&engine, 1, 1, UINT16_MAX);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, focused_index(), 1);
    live = engine;
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    counted(many);
    CHECK(test, restore((JuiBytes){log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)}));
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, focused_index(), 1);
    CHECK_EQ_U64(test, engine.frame.digest, live.frame.digest);
}

static void a_double_in_view_of_a_focus_far_below(ctest_t *test) {
    static const uint32_t far = many - 2;
    counted(many);
    kit_scroll(&engine, 1, 1, UINT16_MAX);
    jui_engine_frame(&engine);
    focus(far);
    kit_scroll(&engine, 1, 1, -INT16_MAX);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, focused_index(), far);
    number_item(0, far);
    jui_engine_frame(&engine);
    uint32_t holders = 0;
    for (uint32_t node = 0; node < engine.frame.nodes; node++) {
        holders += engine.frame.parent[node] == 0 && engine.frame.item[node] == engine.focus.item ? 1 : 0;
    }
    CHECK_EQ_U64(test, holders, 1);
}

static void a_key_after_a_change_gets_a_frame_first(ctest_t *test) {
    counted(few);
    focus(0);
    number_item(0, few);
    number_item(1, 0);
    CHECK(test, engine.data_unsettled);
    kit_pointer_at(&engine, records_pointer_move, (KitPlace){1, 1, 1});
    CHECK(test, engine.data_unsettled);
    CHECK_EQ_U64(test, focused_index(), 0);
    jui_engine_frame(&engine);
    number_item(1, 1);
    number_item(2, 0);
    kit_key(&engine, records_key_named_base + records_named_f1, 0);
    CHECK(test, !engine.data_unsettled);
    CHECK_EQ_U64(test, focused_index(), 2);
}

CTEST_SUITE("item_id",
            { "the_search_for_the_focus_ends_in_an_item_that_holds_itself", the_search_for_the_focus_ends_in_an_item_that_holds_itself },
            { "the_focus_deep_in_a_wide_item_keeps_it_built", the_focus_deep_in_a_wide_item_keeps_it_built },
            { "a_key_after_a_change_gets_a_frame_first", a_key_after_a_change_gets_a_frame_first },
            { "a_double_in_view_of_a_focus_far_below", a_double_in_view_of_a_focus_far_below },
            { "a_replay_keeps_the_focused_item_built", a_replay_keeps_the_focused_item_built },
            { "the_key_goes_with_the_item", the_key_goes_with_the_item },
            { "nothing_has_the_focus_of_a_removed_item", nothing_has_the_focus_of_a_removed_item },
            { "two_items_with_one_id_have_two_keys", two_items_with_one_id_have_two_keys },
            { "a_double_far_above_counts_too", a_double_far_above_counts_too },
            { "a_focused_item_far_away_is_found", a_focused_item_far_away_is_found },
            { "numbers_and_missing_ids", numbers_and_missing_ids },
            { "kept_state_goes_with_the_item", kept_state_goes_with_the_item })
