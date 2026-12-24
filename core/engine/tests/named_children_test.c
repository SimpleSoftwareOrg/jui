#include <stdio.h>

#include "core/engine/engine.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { slot_root, slot_named, item_total = 60, older = 10, screen_width = 300, screen_height = 200, wheel = 70, name_bytes = 16 };

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

typedef struct {
    uint32_t slot;
    SdkPoint point;
} Seen;

static Seen first_seen(JuiEngine *target) {
    uint32_t child = kit_first_item(target, 0);
    return (Seen){jui_component_slot_id(&target->tables, target->frame.row[child]), target->frame.point[child]};
}

static Seen name_children(JuiEngine *target, uint32_t from) {
    uint32_t children[item_total];
    for (uint32_t i = from; i < item_total; i++) {
        children[i - from] = slot_named + i;
    }
    kit_children(target, slot_root, children, item_total - from);
    jui_engine_frame(target);
    return first_seen(target);
}

static void put_child(JuiEngine *target, uint32_t child) {
    char name[name_bytes];
    snprintf(name, sizeof name, "child%u", child);
    kit_component(target, slot_named + child, name, child % 3 == 0 ? "Slider" : "Text");
    kit_text(target, slot_named + child, "text", name);
}

static void page_of_children(JuiEngine *target, bool backward) {
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, screen_width, screen_height);
    kit_component(target, slot_root, "root", "List");
    for (uint32_t i = 0; i < item_total; i++) {
        put_child(target, backward ? item_total - 1 - i : i);
    }
}

static Seen turned(void) {
    (void)kit_scroll(&engine, 1, 1, wheel);
    jui_engine_frame(&engine);
    return first_seen(&engine);
}

static void children_put_in_front_leave_what_is_read(ctest_t *test) {
    page_of_children(&engine, false);
    (void)name_children(&engine, older);
    for (uint32_t i = 1; i <= older; i++) {
        Seen before = turned();
        Seen more = name_children(&engine, 0);
        CHECK_EQ_U64(test, more.slot, before.slot);
        CHECK_EQ_U64(test, more.point, before.point);
        CHECK_EQ_U64(test, name_children(&engine, older).point, before.point);
    }
}

static void at_the_very_top_the_new_children_show(ctest_t *test) {
    page_of_children(&engine, false);
    Seen before = name_children(&engine, older);
    Seen more = name_children(&engine, 0);
    CHECK_EQ_U64(test, more.slot + older, before.slot);
    CHECK_EQ_U64(test, more.point, before.point);
}

static bool restore(void) {
    static JuiSnapshotState state;
    uint32_t offset = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    jui_replay_init(&replay, 1);
    bool applied = jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    applied = applied && jui_snapshot_find(log, &offset, &state) == jui_snapshot_ok;
    while (applied && entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry)) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    }
    return applied && entry.kind == jui_replay_state;
}

static void a_restored_page_finds_its_child_in_another_row(ctest_t *test) {
    page_of_children(&engine, false);
    (void)name_children(&engine, older);
    Seen before = turned();
    page_of_children(&twin, true);
    CHECK(test, restore());
    CHECK(test, jui_component_row(&twin.tables, before.slot) != jui_component_row(&engine.tables, before.slot));
    Seen more = name_children(&twin, 0);
    CHECK_EQ_U64(test, more.slot, before.slot);
    CHECK_EQ_U64(test, more.point, before.point);
}

CTEST_SUITE("named_children",
            {"children_put_in_front_leave_what_is_read", children_put_in_front_leave_what_is_read},
            {"at_the_very_top_the_new_children_show", at_the_very_top_the_new_children_show},
            {"a_restored_page_finds_its_child_in_another_row", a_restored_page_finds_its_child_in_another_row})
