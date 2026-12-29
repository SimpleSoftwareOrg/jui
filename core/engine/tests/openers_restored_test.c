#include <stdio.h>

#include "core/engine/engine.h"
#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum { slot_root, slot_item, slot_label };
enum {
    view_width = 300,
    view_height = 600,
    few = 3,
    second = 1,
    trap_page = 3,
    trap_back = 4,
    trap_unknown = 77,
    text_bytes = 32,
    foreign = 0xFFFFFF0
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static void order(const uint32_t *identifiers, uint32_t count) {
    kit_data_length(&engine, "/rows", count);
    for (uint32_t i = 0; i < count; i++) {
        char path[text_bytes];
        char text[text_bytes];
        snprintf(path, sizeof path, "/rows/%u/id", i);
        snprintf(text, sizeof text, "run-%u", identifiers[i]);
        kit_data_text(&engine, path, text);
    }
    jui_engine_frame(&engine);
}

static uint32_t index_of_focus(const JuiEngine *target) {
    for (uint32_t i = 0; i < target->frame.target_count; i++) {
        const JuiTarget *own = &target->frame.targets[i];
        if (own->row == target->focus.row && own->item == target->focus.item) {
            return target->frame.index[own->node];
        }
    }
    return jui_row_none;
}

static void screen(JuiEngine *target) {
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, view_width, view_height);
    kit_component(target, slot_root, "root", "List");
    kit_template(target, slot_root, slot_item, "/rows");
    kit_component(target, slot_item, "item", "Button");
    kit_child_at(target, slot_item, "child", slot_label);
    kit_component(target, slot_label, "label", "Text");
    kit_text(target, slot_label, "text", "Table");
}

static JuiScope left_from_second(void) {
    static const uint32_t all[] = {1, 2, 3};
    screen(&engine);
    order(all, few);
    const JuiFrame *frame = &engine.frame;
    engine.focus.row = jui_component_row(&engine.tables, slot_item);
    engine.focus.item = frame->item[frame->first[0] + second];
    jui_engine_frame(&engine);
    JuiFocus *focus = &engine.focus;
    JuiScope scope = {frame->row[0], frame->item[0], focus->row, focus->item, trap_page, focus->list, focus->index, focus->caret, focus->anchor};
    focus->row = jui_row_none;
    focus->item = jui_row_none;
    focus->list = jui_row_none;
    focus->index = 0;
    return scope;
}

static bool restored_with(JuiScope scope) {
    static JuiSnapshotState state;
    uint32_t place = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    engine.scopes[0] = scope;
    engine.scope_count = 1;
    screen(&twin);
    jui_replay_init(&replay, 1);
    bool applied = jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    applied = applied && jui_snapshot_find(log, &place, &state) == jui_snapshot_ok;
    while (applied && entry.kind != jui_replay_state && jui_replay_next(log, &place, &entry)) {
        applied = jui_snapshot_apply(&twin, &entry) == jui_snapshot_ok;
    }
    jui_engine_frame(&twin);
    return applied && entry.kind == jui_replay_state;
}

static void a_restored_page_gives_the_focus_back(ctest_t *test) {
    JuiScope scope = left_from_second();
    CHECK(test, restored_with(scope));
    CHECK_EQ_U64(test, index_of_focus(&twin), second);
    CHECK_EQ_U64(test, twin.focus.item, scope.opener_item);
    CHECK_EQ_U64(test, twin.scope_count, 0);
}

static void a_restored_page_gives_it_to_the_next_row(ctest_t *test) {
    static const uint32_t rest[] = {1, 3};
    JuiScope scope = left_from_second();
    order(rest, few - 1);
    CHECK(test, restored_with(scope));
    CHECK_EQ_U64(test, index_of_focus(&twin), second);
    CHECK(test, twin.focus.item != scope.opener_item);
}

static void holds_nothing_foreign(ctest_t *test, JuiScope scope) {
    CHECK(test, restored_with(scope));
    jui_engine_frame(&twin);
    CHECK_EQ_U64(test, twin.scope_count, 0);
    bool page = twin.focus.row == twin.frame.row[0] && twin.focus.item == twin.frame.item[0];
    CHECK(test, twin.focus.row == jui_row_none || page || index_of_focus(&twin) < few);
}

static void a_foreign_entry_is_harmless(ctest_t *test) {
    JuiScope good = left_from_second();
    JuiScope lost_list = good;
    lost_list.list = foreign;
    lost_list.index = foreign;
    holds_nothing_foreign(test, lost_list);
    JuiScope lost_item = good;
    lost_item.opener_item = foreign;
    lost_item.index = UINT32_MAX;
    holds_nothing_foreign(test, lost_item);
    JuiScope nowhere = {foreign, foreign, foreign, foreign, trap_page, foreign, foreign, 0, 0};
    holds_nothing_foreign(test, nowhere);
    nowhere.trap = trap_back;
    holds_nothing_foreign(test, nowhere);
    good.trap = trap_unknown;
    holds_nothing_foreign(test, good);
}

CTEST_SUITE("openers_restored",
            {"a_restored_page_gives_the_focus_back", a_restored_page_gives_the_focus_back},
            {"a_restored_page_gives_it_to_the_next_row", a_restored_page_gives_it_to_the_next_row},
            {"a_foreign_entry_is_harmless", a_foreign_entry_is_harmless})
