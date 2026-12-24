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
    test_state_entry_bytes = 1689,
    entry_length_back = 4
};

#define STATE_FIELD(member) (((JuiSnapshotState *)0)->member)
#define STATE_ALIGNMENT(member) _Alignof(__typeof__(STATE_FIELD(member)))
#define STATE_MEMBER(member) listed_member(#member, offsetof(JuiSnapshotState, member), sizeof STATE_FIELD(member), STATE_ALIGNMENT(member))

typedef struct {
    const char *name;
    uint32_t offset;
    uint32_t size;
    uint32_t alignment;
} StateMember;

enum { state_member_count = 43 };

static StateMember state_members[state_member_count];

static StateMember listed_member(const char *name, size_t offset, size_t size, size_t alignment) {
    return (StateMember){name, (uint32_t)offset, (uint32_t)size, (uint32_t)alignment};
}

static void list_state_members(void) {
    const StateMember listed[] = {
        STATE_MEMBER(layout_hash), STATE_MEMBER(records), STATE_MEMBER(sequence), STATE_MEMBER(surface),
        STATE_MEMBER(focus_slot), STATE_MEMBER(focus_item), STATE_MEMBER(focus_list), STATE_MEMBER(focus_index), STATE_MEMBER(caret), STATE_MEMBER(anchor),
        STATE_MEMBER(cut_slot), STATE_MEMBER(cut_item), STATE_MEMBER(cut_text),
        STATE_MEMBER(pressed_slot), STATE_MEMBER(keyboard), STATE_MEMBER(caret_reveal), STATE_MEMBER(hover_slot),
        STATE_MEMBER(hover_item), STATE_MEMBER(hover_at), STATE_MEMBER(input_cause), STATE_MEMBER(outbox_sequence),
        STATE_MEMBER(windows_asked), STATE_MEMBER(rows), STATE_MEMBER(local_bytes), STATE_MEMBER(item_state_count),
        STATE_MEMBER(item_state_dropped), STATE_MEMBER(said), STATE_MEMBER(say_next), STATE_MEMBER(refused), STATE_MEMBER(windows),
        STATE_MEMBER(scope_count), STATE_MEMBER(gutter_count), STATE_MEMBER(gutters), STATE_MEMBER(drag),
        STATE_MEMBER(clock), STATE_MEMBER(packages), STATE_MEMBER(tab_pending), STATE_MEMBER(focus_order),
        STATE_MEMBER(press), STATE_MEMBER(capture), STATE_MEMBER(long_press), STATE_MEMBER(history),
        STATE_MEMBER(theme)};
    _Static_assert(sizeof listed == sizeof state_members, "the count matches the list");
    memcpy(state_members, listed, sizeof listed);
}

static const uint64_t hash_basis = 0xcbf29ce484222325ULL;
static const uint64_t hash_prime = 0x100000001b3ULL;
static const char item_keys[] = "an item's key holds its list";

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
    JuiSnapshotStatus status = jui_snapshot_find(log, &offset, &state);
    if (status != jui_snapshot_ok) {
        return status;
    }
    JuiReplayEntry entry;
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
    target->item_states.anchors[1] = (JuiAnchor){12, 34, 560, 78};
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
        CHECK(test, memcmp(&twin.item_states.anchors[i], &engine.item_states.anchors[i], sizeof(JuiAnchor)) == 0);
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

static uint64_t mixed(uint64_t hash, const void *bytes, size_t length) {
    const uint8_t *byte = bytes;
    for (size_t i = 0; i < length; i++) {
        hash = (hash ^ byte[i]) * hash_prime;
    }
    return hash;
}

static uint64_t computed_layout_hash(void) {
    list_state_members();
    uint64_t hash = hash_basis;
    for (uint32_t i = 0; i < state_member_count; i++) {
        const StateMember *member = &state_members[i];
        hash = mixed(hash, member->name, strlen(member->name) + 1);
        hash = mixed(hash, &member->offset, sizeof member->offset);
        hash = mixed(hash, &member->size, sizeof member->size);
    }
    const uint32_t element_sizes[] = {sizeof(JuiScope), sizeof(JuiSnapshotItemState), sizeof(JuiSnapshotRow), sizeof(JuiChange)};
    hash = mixed(hash, element_sizes, sizeof element_sizes);
    return mixed(hash, item_keys, sizeof item_keys);
}

static void every_member_is_listed(ctest_t *test) {
    list_state_members();
    uint32_t end = 0;
    for (uint32_t i = 0; i < state_member_count; i++) {
        const StateMember *member = &state_members[i];
        uint32_t next = (end + member->alignment - 1) / member->alignment * member->alignment;
        CHECK_EQ_U64(test, member->offset, next);
        end = member->offset + member->size;
    }
    CHECK_EQ_U64(test, end, sizeof(JuiSnapshotState));
}

static void layout_marker_matches_the_layout(ctest_t *test) {
    CHECK_EQ_U64(test, jui_snapshot_layout_hash, computed_layout_hash());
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
    entry = state_entry(log);
    CHECK_EQ_U64(test, jui_snapshot_apply(&twin, &entry), jui_snapshot_layout);
}

static JuiBytes without_marker(JuiBytes log) {
    JuiReplayEntry entry = state_entry(log);
    uint32_t place = (uint32_t)(entry.bytes.bytes - log.bytes);
    uint32_t marker = sizeof jui_snapshot_layout_hash;
    uint32_t length = entry.bytes.length - marker;
    memmove(log_bytes + place, log_bytes + place + marker, log.length - place - marker);
    memcpy(log_bytes + place - entry_length_back, &length, sizeof length);
    return (JuiBytes){log_bytes, log.length - marker};
}

static void state_without_a_marker_is_another_layout(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    JuiBytes old = without_marker(write_snapshot());
    JuiReplayEntry entry = state_entry(old);
    CHECK_EQ_U64(test, entry.kind, jui_replay_state);
    uint32_t records = 0;
    memcpy(&records, entry.bytes.bytes, sizeof records);
    CHECK(test, records > 0);
    CHECK_EQ_U64(test, restore_snapshot_status(old), jui_snapshot_layout);
    CHECK_EQ_U64(test, jui_snapshot_apply(&twin, &entry), jui_snapshot_layout);
}

static void log_without_a_snapshot_is_malformed(ctest_t *test) {
    jui_replay_init(&replay, 1);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    CHECK_EQ_U64(test, restore_snapshot_status(log), jui_snapshot_malformed);
}

static void what_was_not_sent_is_said_after_a_restore(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    jui_frame_say(&engine, 0, jui_said_too_long);
    engine.say_next = jui_said_lost;
    engine.notices[0].refused = true;
    CHECK_EQ_U64(test, restore_snapshot_status(write_snapshot()), jui_snapshot_ok);
    const JuiNotice *notice = &twin.notices[twin.surface];
    CHECK_EQ_U64(test, notice->said, jui_said_too_long);
    CHECK_EQ_U64(test, twin.say_next, jui_said_lost);
    CHECK(test, notice->refused);
    CHECK_EQ_U64(test, notice->told, 1u << jui_limit_action);
    jui_frame_say(&engine, 0, jui_said_changed);
    CHECK_EQ_U64(test, restore_snapshot_status(write_snapshot()), jui_snapshot_ok);
    CHECK(test, notice->said == jui_said_changed && notice->told == 0);
}

CTEST_SUITE("snapshot_item_states",
            { "item_states_are_restored_in_order", item_states_are_restored_in_order },
            { "empty_item_states_clear_target", empty_item_states_clear_target },
            { "history_is_restored", history_is_restored },
            { "every_member_is_listed", every_member_is_listed },
            { "layout_marker_matches_the_layout", layout_marker_matches_the_layout },
            { "state_entry_length_is_pinned", state_entry_length_is_pinned },
            { "wrong_layout_marker_is_refused", wrong_layout_marker_is_refused },
            { "state_without_a_marker_is_another_layout", state_without_a_marker_is_another_layout },
            { "log_without_a_snapshot_is_malformed", log_without_a_snapshot_is_malformed },
            { "what_was_not_sent_is_said_after_a_restore", what_was_not_sent_is_said_after_a_restore })
