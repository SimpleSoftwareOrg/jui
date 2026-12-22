#include <stddef.h>
#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"

enum {
    test_surface = 0,
    slot_root = 0,
    slot_first = 1,
    slot_second = 2,
    test_item_count = 3,
    test_dropped = 2,
    test_changes = 2,
    test_history_bytes = 24,
    test_caret = 5,
    test_state_bytes = 472,
    test_state_entry_bytes = 1021,
    offset_layout_hash = 0,
    offset_records = 8,
    offset_windows = 88,
    offset_drag = 192,
    offset_clock = 368,
    offset_long_press = 416,
    offset_history = 440
};

static const uint64_t expected_layout_hash = 0xab528f843a271641ULL;

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static _Alignas(8) uint8_t record_buffer[1024];
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static RecordsWriter writer;
static uint32_t next_sequence = 1;

static void *begin_record(uint32_t kind) {
    records_writer_open(&writer, record_buffer, sizeof record_buffer, next_sequence++);
    return records_writer_start(&writer, kind, 0);
}

static RecordsSpan tail_text(const char *text) {
    return records_writer_tail(&writer, text, (uint32_t)strlen(text));
}

static bool finish_record(JuiEngine *target) {
    JuiBytes bytes = {record_buffer, records_writer_finish(&writer)};
    return jui_engine_apply(target, bytes) == jui_apply_ok;
}

static bool add_component(JuiEngine *target, uint32_t slot, const char *identifier, const char *type) {
    RecordsComponent *record = begin_record(records_kind_component);
    record->surface = test_surface;
    record->component = slot;
    record->catalog = 0;
    record->type = RECORDS_NONE;
    record->component_id = tail_text(identifier);
    record->type_name = tail_text(type);
    return finish_record(target);
}

static bool add_surface(JuiEngine *target) {
    jui_engine_init(target);
    RecordsCatalog *catalog = begin_record(records_kind_catalog);
    catalog->catalog = 0;
    catalog->catalog_id = tail_text("https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json");
    bool applied = finish_record(target);
    RecordsSurfaceCreate *surface = begin_record(records_kind_surface_create);
    surface->surface = test_surface;
    surface->catalog = 0;
    surface->surface_id = tail_text("main");
    applied = applied && finish_record(target);
    applied = applied && add_component(target, slot_root, "root", "Column");
    applied = applied && add_component(target, slot_first, "first", "Text");
    applied = applied && add_component(target, slot_second, "second", "Text");
    jui_engine_frame(target);
    return applied;
}

static JuiBytes write_snapshot(void) {
    jui_replay_init(&replay, 1);
    (void)jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    return log;
}

static JuiSnapshotStatus restore_snapshot_status(JuiBytes log) {
    uint32_t offset = 0;
    static JuiSnapshotState state;
    if (!jui_snapshot_find(log, &offset, &state)) {
        return jui_snapshot_malformed;
    }
    JuiReplayEntry entry;
    JuiSnapshotStatus status = jui_snapshot_ok;
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && status == jui_snapshot_ok) {
        status = jui_snapshot_apply(&twin, &entry);
        more = entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry);
    }
    return status;
}

static bool restore_snapshot(JuiBytes log) {
    return restore_snapshot_status(log) == jui_snapshot_ok;
}

static JuiReplayEntry state_entry(JuiBytes log) {
    uint32_t offset = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    while (jui_replay_next(log, &offset, &entry)) {
        if (entry.kind == jui_replay_state) {
            return entry;
        }
    }
    entry.bytes.length = 0;
    return entry;
}

static void populate_item_states(JuiEngine *target) {
    uint32_t first_row = jui_component_row(&target->tables, slot_first);
    uint32_t second_row = jui_component_row(&target->tables, slot_second);
    target->item_states.items[0] = (JuiItemState){second_row, 7, 11};
    target->item_states.items[1] = (JuiItemState){first_row, 3, 29};
    target->item_states.items[2] = (JuiItemState){second_row, 1, 47};
    target->item_states.count = test_item_count;
    target->item_states.dropped = test_dropped;
}

static void item_states_are_restored_in_order(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    populate_item_states(&engine);
    twin.item_states.items[0] = (JuiItemState){jui_component_row(&twin.tables, slot_root), 99, 123};
    twin.item_states.count = 1;
    twin.item_states.dropped = 9;
    CHECK(test, restore_snapshot(write_snapshot()));
    CHECK_EQ_U64(test, twin.item_states.count, test_item_count);
    CHECK_EQ_U64(test, twin.item_states.dropped, test_dropped);
    for (uint32_t i = 0; i < test_item_count; i++) {
        uint32_t want_slot = jui_component_slot_id(&engine.tables, engine.item_states.items[i].row);
        uint32_t got_slot = jui_component_slot_id(&twin.tables, twin.item_states.items[i].row);
        CHECK_EQ_U64(test, got_slot, want_slot);
        CHECK_EQ_U64(test, twin.item_states.items[i].item, engine.item_states.items[i].item);
        CHECK_EQ_U64(test, twin.item_states.items[i].value, engine.item_states.items[i].value);
    }
}

static void empty_item_states_clear_target(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    populate_item_states(&twin);
    CHECK(test, restore_snapshot(write_snapshot()));
    CHECK_EQ_U64(test, twin.item_states.count, 0);
    CHECK_EQ_U64(test, twin.item_states.dropped, 0);
}

static void populate_history(JuiHistory *line) {
    line->changes[0] = (JuiChange){0, 4, 8, jui_change_typing, 1};
    line->changes[1] = (JuiChange){12, 4, 8, jui_change_erasing, 2};
    for (uint32_t i = 0; i < test_history_bytes; i++) {
        line->bytes[i] = (uint8_t)(i + 1);
    }
    line->count = test_changes;
    line->done = 1;
    line->used = test_history_bytes;
    line->surface = test_surface;
    line->caret = test_caret;
    line->hint = jui_change_typing;
    line->hint_caret = test_caret;
}

static void history_is_restored(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    populate_history(&engine.history);
    CHECK(test, restore_snapshot(write_snapshot()));
    CHECK_EQ_U64(test, jui_frame_history_state(&twin, test_surface), jui_frame_history_state(&engine, test_surface));
    CHECK_EQ_U64(test, jui_frame_history_state(&twin, test_surface), jui_history_can_undo | jui_history_can_redo);
    CHECK_EQ_U64(test, twin.history.used, test_history_bytes);
    CHECK_EQ_U64(test, twin.history.caret, test_caret);
    CHECK_EQ_U64(test, twin.history.hint, jui_change_typing);
    CHECK(test, memcmp(twin.history.changes, engine.history.changes, test_changes * sizeof(JuiChange)) == 0);
    CHECK(test, memcmp(twin.history.bytes, engine.history.bytes, test_history_bytes) == 0);
}

static void populate_all_sections(JuiEngine *target) {
    populate_item_states(target);
    populate_history(&target->history);
    JuiLocalText *text = &target->local_texts.texts[0];
    text->row = jui_component_row(&target->tables, slot_first);
    text->item = 2;
    text->length = 5;
    memcpy(text->bytes, "draft", 5);
    target->local_texts.count = 1;
    target->routing.book.entries[0].serial = 1;
    target->routing.book.entries[0].state = 1;
    target->routing.book.error_used = 1;
    jui_component_set_state(&target->tables, jui_component_row(&target->tables, slot_root), 7);
}

static void layout_marker_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, jui_snapshot_layout_hash, expected_layout_hash);
    CHECK_EQ_U64(test, sizeof(JuiSnapshotState), test_state_bytes);
    CHECK_EQ_U64(test, offsetof(JuiSnapshotState, layout_hash), offset_layout_hash);
    CHECK_EQ_U64(test, offsetof(JuiSnapshotState, records), offset_records);
    CHECK_EQ_U64(test, offsetof(JuiSnapshotState, windows), offset_windows);
    CHECK_EQ_U64(test, offsetof(JuiSnapshotState, drag), offset_drag);
    CHECK_EQ_U64(test, offsetof(JuiSnapshotState, clock), offset_clock);
    CHECK_EQ_U64(test, offsetof(JuiSnapshotState, long_press), offset_long_press);
    CHECK_EQ_U64(test, offsetof(JuiSnapshotState, history), offset_history);
}

static void state_entry_length_is_pinned(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    populate_all_sections(&engine);
    JuiBytes log = write_snapshot();
    JuiReplayEntry entry = state_entry(log);
    CHECK_EQ_U64(test, entry.kind, jui_replay_state);
    CHECK_EQ_U64(test, entry.bytes.length, test_state_entry_bytes);
}

static void wrong_layout_marker_is_refused(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    JuiBytes log = write_snapshot();
    JuiReplayEntry entry = state_entry(log);
    CHECK_EQ_U64(test, entry.kind, jui_replay_state);
    uint64_t wrong = jui_snapshot_layout_hash ^ 1;
    uint32_t place = (uint32_t)(entry.bytes.bytes - log.bytes);
    memcpy(log_bytes + place, &wrong, sizeof wrong);
    CHECK_EQ_U64(test, restore_snapshot_status(log), jui_snapshot_layout);
}

CTEST_SUITE("snapshot_item_states",
            { "item_states_are_restored_in_order", item_states_are_restored_in_order },
            { "empty_item_states_clear_target", empty_item_states_clear_target },
            { "history_is_restored", history_is_restored },
            { "layout_marker_is_pinned", layout_marker_is_pinned },
            { "state_entry_length_is_pinned", state_entry_length_is_pinned },
            { "wrong_layout_marker_is_refused", wrong_layout_marker_is_refused })
