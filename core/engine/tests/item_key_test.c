#include <stdio.h>
#include <string.h>

#include "core/sdk/sdk.h"
#include "core/snapshot/snapshot.h"
#include "core/frame/scroll.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_open,
    slot_paid,
    slot_field,
    item_count = 3
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static void put_field(JuiEngine *target) {
    kit_component(target, slot_field, "field", "TextField");
    kit_bound(target, slot_field, "value", "name");
}

static void put_list(JuiEngine *target, uint32_t slot, const char *identifier, const char *items) {
    kit_component(target, slot, identifier, "List");
    kit_template(target, slot, slot_field, items);
}

static void put_root(JuiEngine *target, uint32_t lists) {
    static const uint32_t children[] = {slot_paid, slot_open};
    kit_component(target, slot_root, "root", "Column");
    kit_children(target, slot_root, children, lists);
}

static void put_items(JuiEngine *target, const char *items) {
    static char path[32];
    for (uint32_t i = 0; i < item_count; i++) {
        snprintf(path, sizeof path, "%s/%u/name", items, i);
        kit_data_text(target, path, "Row");
    }
}

static void start(JuiEngine *target) {
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, 300, 600);
    put_items(target, "/open");
    put_items(target, "/paid");
}

static uint32_t item_of(const JuiEngine *target, uint32_t list, uint32_t index) {
    return kit_first_item(target, kit_node_of(target, list)) + index;
}

static bool focused(const JuiEngine *target, uint32_t node) {
    return target->focus.row == target->frame.row[node] && target->focus.item == target->frame.item[node];
}

static uint32_t focused_count(const JuiEngine *target) {
    uint32_t count = 0;
    for (uint32_t node = 0; node < target->frame.nodes; node++) {
        count += focused(target, node) ? 1 : 0;
    }
    return count;
}

static bool text_is(const JuiEngine *target, const char *pointer, const char *want) {
    JuiBytes where = {(const uint8_t *)pointer, (uint32_t)strlen(pointer)};
    return kit_text_is(jui_data_text(&target->data, jui_data_find(&target->data, jui_data_root(&target->data, kit_surface), where)), want);
}

static void focus_paid_item(void) {
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    kit_key(&engine, records_key_named_base + records_named_tab, 0);
    jui_engine_frame(&engine);
}

static void a_second_list_leaves_the_focus(ctest_t *test) {
    start(&engine);
    put_list(&engine, slot_paid, "paid", "/paid");
    put_field(&engine);
    put_root(&engine, 1);
    jui_engine_frame(&engine);
    focus_paid_item();
    CHECK(test, focused(&engine, item_of(&engine, slot_paid, 1)));
    uint32_t key = engine.focus.item;
    put_list(&engine, slot_open, "open", "/open");
    put_root(&engine, 2);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.focus.item, key);
    CHECK(test, focused(&engine, item_of(&engine, slot_paid, 1)));
    CHECK_EQ_U64(test, focused_count(&engine), 1);
    kit_type(&engine, "x");
    CHECK(test, text_is(&engine, "/paid/1/name", "x"));
    CHECK(test, text_is(&engine, "/open/1/name", "Row"));
}

static bool restore(JuiBytes log) {
    uint32_t offset = 0;
    static JuiSnapshotState state;
    if (jui_snapshot_find(log, &offset, &state) != jui_snapshot_ok) {
        return false;
    }
    JuiReplayEntry entry;
    bool applied = true;
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && applied) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
        more = entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry);
    }
    return applied;
}

static void other_rows_keep_the_focus(ctest_t *test) {
    start(&engine);
    put_list(&engine, slot_paid, "paid", "/paid");
    put_list(&engine, slot_open, "open", "/open");
    put_field(&engine);
    put_root(&engine, 2);
    jui_engine_frame(&engine);
    focus_paid_item();
    start(&twin);
    put_root(&twin, 2);
    put_field(&twin);
    put_list(&twin, slot_open, "open", "/open");
    put_list(&twin, slot_paid, "paid", "/paid");
    CHECK(test, jui_component_row(&twin.tables, slot_paid) != jui_component_row(&engine.tables, slot_paid));
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    CHECK(test, restore((JuiBytes){log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)}));
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.focus.item, engine.focus.item);
    CHECK(test, focused(&twin, item_of(&twin, slot_paid, 1)));
    CHECK_EQ_U64(test, focused_count(&twin), 1);
    kit_type(&twin, "x");
    CHECK(test, text_is(&twin, "/paid/1/name", "x"));
    CHECK(test, text_is(&twin, "/open/1/name", "Row"));
}

static uint64_t identity_of(uint32_t node) {
    jui_frame_enter(&engine);
    return sdk_identity(node);
}

static void an_identity_outlives_the_node(ctest_t *test) {
    start(&engine);
    kit_viewport(&engine, 300, 60);
    put_list(&engine, slot_root, "root", "/open");
    put_field(&engine);
    jui_engine_frame(&engine);
    uint32_t first = item_of(&engine, slot_root, 0);
    uint64_t second_item = identity_of(first + 1);
    CHECK(test, identity_of(first) != second_item);
    jui_frame_scroll_to(&engine, 0, kit_item_step(&engine, 0));
    jui_engine_frame(&engine);
    jui_engine_frame(&engine);
    CHECK_EQ_U64(test, engine.frame.index[item_of(&engine, slot_root, 0)], 1);
    CHECK_EQ_U64(test, item_of(&engine, slot_root, 0), first);
    CHECK_EQ_U64(test, identity_of(first), second_item);
    CHECK_EQ_U64(test, identity_of(sdk_node_none), UINT64_MAX);
}

CTEST_SUITE("item_key",
            { "a_second_list_leaves_the_focus", a_second_list_leaves_the_focus },
            { "other_rows_keep_the_focus", other_rows_keep_the_focus },
            { "an_identity_outlives_the_node", an_identity_outlives_the_node })
