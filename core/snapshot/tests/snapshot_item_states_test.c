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
    test_rows = 1,
    test_changes = 2,
    test_history_bytes = 24,
    test_caret = 5,
    test_draft_bytes = 5,
    test_local_head_bytes = 12,
    test_kept_count = 2,
    test_kept_first = 18,
    test_kept_second = 3,
    test_route_entry_bytes = 48,
    test_route_book_bytes = 20,
    test_name_bytes = 24,
    entry_length_back = 4
};

#define STATE_FIELD(member) (((JuiSnapshotState *)0)->member)
#define STATE_ALIGNMENT(member) _Alignof(__typeof__(STATE_FIELD(member)))
#define STATE_NAME(member) #member
#define STATE_OFFSET(member) offsetof(JuiSnapshotState, member)
#define STATE_SIZE(member) sizeof(STATE_FIELD(member))

typedef struct {
    const char *name;
    uint32_t offset;
    uint32_t size;
    uint32_t alignment;
} StateMember;

static StateMember state_members[] = {
    {STATE_NAME(layout_hash), STATE_OFFSET(layout_hash), STATE_SIZE(layout_hash), STATE_ALIGNMENT(layout_hash)},
    {STATE_NAME(records), STATE_OFFSET(records), STATE_SIZE(records), STATE_ALIGNMENT(records)},
    {STATE_NAME(sequence), STATE_OFFSET(sequence), STATE_SIZE(sequence), STATE_ALIGNMENT(sequence)},
    {STATE_NAME(surface), STATE_OFFSET(surface), STATE_SIZE(surface), STATE_ALIGNMENT(surface)},
    {STATE_NAME(focus_slot), STATE_OFFSET(focus_slot), STATE_SIZE(focus_slot), STATE_ALIGNMENT(focus_slot)},
    {STATE_NAME(focus_item), STATE_OFFSET(focus_item), STATE_SIZE(focus_item), STATE_ALIGNMENT(focus_item)},
    {STATE_NAME(focus_list), STATE_OFFSET(focus_list), STATE_SIZE(focus_list), STATE_ALIGNMENT(focus_list)},
    {STATE_NAME(focus_index), STATE_OFFSET(focus_index), STATE_SIZE(focus_index), STATE_ALIGNMENT(focus_index)},
    {STATE_NAME(caret), STATE_OFFSET(caret), STATE_SIZE(caret), STATE_ALIGNMENT(caret)},
    {STATE_NAME(anchor), STATE_OFFSET(anchor), STATE_SIZE(anchor), STATE_ALIGNMENT(anchor)},
    {STATE_NAME(cut_slot), STATE_OFFSET(cut_slot), STATE_SIZE(cut_slot), STATE_ALIGNMENT(cut_slot)},
    {STATE_NAME(cut_item), STATE_OFFSET(cut_item), STATE_SIZE(cut_item), STATE_ALIGNMENT(cut_item)},
    {STATE_NAME(cut_text), STATE_OFFSET(cut_text), STATE_SIZE(cut_text), STATE_ALIGNMENT(cut_text)},
    {STATE_NAME(keyboard), STATE_OFFSET(keyboard), STATE_SIZE(keyboard), STATE_ALIGNMENT(keyboard)},
    {STATE_NAME(caret_reveal), STATE_OFFSET(caret_reveal), STATE_SIZE(caret_reveal), STATE_ALIGNMENT(caret_reveal)},
    {STATE_NAME(hover_slot), STATE_OFFSET(hover_slot), STATE_SIZE(hover_slot), STATE_ALIGNMENT(hover_slot)},
    {STATE_NAME(hover_item), STATE_OFFSET(hover_item), STATE_SIZE(hover_item), STATE_ALIGNMENT(hover_item)},
    {STATE_NAME(hover_at), STATE_OFFSET(hover_at), STATE_SIZE(hover_at), STATE_ALIGNMENT(hover_at)},
    {STATE_NAME(input_cause), STATE_OFFSET(input_cause), STATE_SIZE(input_cause), STATE_ALIGNMENT(input_cause)},
    {STATE_NAME(outbox_sequence), STATE_OFFSET(outbox_sequence), STATE_SIZE(outbox_sequence), STATE_ALIGNMENT(outbox_sequence)},
    {STATE_NAME(windows_asked), STATE_OFFSET(windows_asked), STATE_SIZE(windows_asked), STATE_ALIGNMENT(windows_asked)},
    {STATE_NAME(rows), STATE_OFFSET(rows), STATE_SIZE(rows), STATE_ALIGNMENT(rows)},
    {STATE_NAME(local_bytes), STATE_OFFSET(local_bytes), STATE_SIZE(local_bytes), STATE_ALIGNMENT(local_bytes)},
    {STATE_NAME(item_state_count), STATE_OFFSET(item_state_count), STATE_SIZE(item_state_count), STATE_ALIGNMENT(item_state_count)},
    {STATE_NAME(item_state_dropped), STATE_OFFSET(item_state_dropped), STATE_SIZE(item_state_dropped), STATE_ALIGNMENT(item_state_dropped)},
    {STATE_NAME(said), STATE_OFFSET(said), STATE_SIZE(said), STATE_ALIGNMENT(said)},
    {STATE_NAME(say_next), STATE_OFFSET(say_next), STATE_SIZE(say_next), STATE_ALIGNMENT(say_next)},
    {STATE_NAME(refused), STATE_OFFSET(refused), STATE_SIZE(refused), STATE_ALIGNMENT(refused)},
    {STATE_NAME(told_bytes), STATE_OFFSET(told_bytes), STATE_SIZE(told_bytes), STATE_ALIGNMENT(told_bytes)},
    {STATE_NAME(windows), STATE_OFFSET(windows), STATE_SIZE(windows), STATE_ALIGNMENT(windows)},
    {STATE_NAME(scope_count), STATE_OFFSET(scope_count), STATE_SIZE(scope_count), STATE_ALIGNMENT(scope_count)},
    {STATE_NAME(gutter_count), STATE_OFFSET(gutter_count), STATE_SIZE(gutter_count), STATE_ALIGNMENT(gutter_count)},
    {STATE_NAME(gutters), STATE_OFFSET(gutters), STATE_SIZE(gutters), STATE_ALIGNMENT(gutters)},
    {STATE_NAME(drag), STATE_OFFSET(drag), STATE_SIZE(drag), STATE_ALIGNMENT(drag)},
    {STATE_NAME(clock), STATE_OFFSET(clock), STATE_SIZE(clock), STATE_ALIGNMENT(clock)},
    {STATE_NAME(packages), STATE_OFFSET(packages), STATE_SIZE(packages), STATE_ALIGNMENT(packages)},
    {STATE_NAME(tab_pending), STATE_OFFSET(tab_pending), STATE_SIZE(tab_pending), STATE_ALIGNMENT(tab_pending)},
    {STATE_NAME(focus_order), STATE_OFFSET(focus_order), STATE_SIZE(focus_order), STATE_ALIGNMENT(focus_order)},
    {STATE_NAME(press), STATE_OFFSET(press), STATE_SIZE(press), STATE_ALIGNMENT(press)},
    {STATE_NAME(acted), STATE_OFFSET(acted), STATE_SIZE(acted), STATE_ALIGNMENT(acted)},
    {STATE_NAME(meant), STATE_OFFSET(meant), STATE_SIZE(meant), STATE_ALIGNMENT(meant)},
    {STATE_NAME(history), STATE_OFFSET(history), STATE_SIZE(history), STATE_ALIGNMENT(history)},
    {STATE_NAME(theme), STATE_OFFSET(theme), STATE_SIZE(theme), STATE_ALIGNMENT(theme)},
    {STATE_NAME(move_count), STATE_OFFSET(move_count), STATE_SIZE(move_count), STATE_ALIGNMENT(move_count)},
    {STATE_NAME(open_count), STATE_OFFSET(open_count), STATE_SIZE(open_count), STATE_ALIGNMENT(open_count)},
    {STATE_NAME(kept_lengths), STATE_OFFSET(kept_lengths), STATE_SIZE(kept_lengths), STATE_ALIGNMENT(kept_lengths)},
    {STATE_NAME(await_count), STATE_OFFSET(await_count), STATE_SIZE(await_count), STATE_ALIGNMENT(await_count)},
};

enum { state_member_count = sizeof state_members / sizeof state_members[0] };

static const uint64_t hash_prime = 1000003;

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

static void populate_kept(JuiEngine *target) {
    target->tables.kept[1].owner = jui_component_row(&target->tables, slot_first);
    target->tables.kept[1].item = 1;
    for (uint32_t i = 0; i < test_kept_first; i++) {
        target->tables.kept[1].words[i] = UINT32_MAX - i;
    }
    memset(&target->tables.kept[3], 0, sizeof target->tables.kept[3]);
    target->tables.kept[3].owner = jui_component_row(&target->tables, slot_second);
    target->tables.kept[3].item = jui_row_none;
    target->tables.kept[3].words[test_kept_second - 1] = 5;
}

static void populate_all_sections(JuiEngine *target) {
    populate_kept(target);
    populate_item_states(target);
    populate_history(&target->history);
    JuiLocalText *text = &target->local_texts.texts[0];
    text->row = jui_component_row(&target->tables, slot_first);
    text->item = 2;
    text->length = test_draft_bytes;
    memcpy(text->bytes, "draft", test_draft_bytes);
    target->local_texts.count = 1;
    target->routing.book.entries[0].serial = 1;
    target->routing.book.entries[0].state = 1;
    target->routing.book.error_used = 1;
    jui_component_set_state(&target->tables, jui_component_row(&target->tables, slot_root), 7);
}

static uint64_t name_hash(const char *name) {
    uint64_t hash = 0;
    size_t length = strlen(name);
    for (uint32_t i = 0; i < test_name_bytes; i++) {
        hash = hash * hash_prime + (i < length ? (uint8_t)name[i] : 0);
    }
    return hash;
}

static uint64_t member_hash(const StateMember *member) {
    return name_hash(member->name) * ((member->offset * hash_prime + member->size) * hash_prime + 1);
}

static uint64_t items_hash(void) {
    const StateMember items[] = {{"state", 0, sizeof(JuiSnapshotState), 0},
                                 {"move", 0, sizeof(JuiMotionKept), 0},
                                 {"open overlay", 0, sizeof(JuiOpenOverlay), 0},
                                 {"scope", 0, sizeof(JuiScope), 0},
                                 {"item state", 0, sizeof(JuiSnapshotItemState), 0},
                                 {"row", 0, sizeof(JuiSnapshotRow), 0},
                                 {"change", 0, sizeof(JuiChange), 0},
                                 {"typed", 0, sizeof(JuiTyped), 0},
                                 {"local text", 0, test_local_head_bytes, 0},
                                 {"await", 0, sizeof(JuiAwait), 0},
                                 {"kept word of an item", 0, sizeof(uint32_t), 0},
                                 {"route entry", 0, test_route_entry_bytes, 0},
                                 {"route book", 0, test_route_book_bytes, 0},
                                 {"route error", 0, sizeof(JuiRouteError), 0}};
    uint64_t hash = name_hash("values in one entry");
    for (uint32_t i = 0; i < sizeof items / sizeof items[0]; i++) {
        hash += member_hash(&items[i]);
    }
    return hash;
}

static uint64_t computed_layout_hash(void) {
    uint64_t hash = items_hash();
    for (uint32_t i = 0; i < state_member_count; i++) {
        hash += member_hash(&state_members[i]);
    }
    return hash;
}

static void every_member_is_listed(ctest_t *test) {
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
    for (uint32_t i = 0; i < state_member_count; i++) {
        CHECK(test, strlen(state_members[i].name) <= test_name_bytes);
    }
    CHECK_EQ_U64(test, jui_snapshot_layout_hash, computed_layout_hash());
}

static void check_other(ctest_t *test, uint32_t index, StateMember changed) {
    StateMember kept = state_members[index];
    state_members[index] = changed;
    CHECK(test, computed_layout_hash() != jui_snapshot_layout_hash);
    state_members[index] = kept;
}

static void every_change_of_a_member_changes_the_marker(ctest_t *test) {
    for (uint32_t i = 0; i < state_member_count; i++) {
        StateMember member = state_members[i];
        check_other(test, i, (StateMember){"renamed", member.offset, member.size, member.alignment});
        check_other(test, i, (StateMember){member.name, member.offset + 4, member.size, member.alignment});
        check_other(test, i, (StateMember){member.name, member.offset, member.size + 4, member.alignment});
        check_other(test, i, (StateMember){member.name, member.offset, 0, member.alignment});
    }
}

static void swapped_members_change_the_marker(ctest_t *test) {
    for (uint32_t i = 1; i < state_member_count; i++) {
        const char *name = state_members[i].name;
        state_members[i].name = state_members[i - 1].name;
        state_members[i - 1].name = name;
        CHECK(test, computed_layout_hash() != jui_snapshot_layout_hash);
        state_members[i - 1].name = state_members[i].name;
        state_members[i].name = name;
    }
    CHECK_EQ_U64(test, computed_layout_hash(), jui_snapshot_layout_hash);
}

static uint32_t kept_bytes(void) {
    return (2 * test_kept_count + test_kept_first + test_kept_second) * sizeof(uint32_t);
}

static uint32_t populated_bytes(void) {
    uint32_t bytes = sizeof(JuiSnapshotState) + jui_scope_cap * sizeof(JuiScope);
    bytes += sizeof(uint32_t) + test_local_head_bytes + test_draft_bytes;
    bytes += test_item_count * sizeof(JuiSnapshotItemState) + test_rows * sizeof(JuiSnapshotRow);
    bytes += test_changes * sizeof(JuiChange) + test_history_bytes;
    bytes += kept_bytes();
    return bytes + test_route_book_bytes + test_route_entry_bytes + sizeof(JuiRouteError);
}

static void state_entry_has_the_parts_of_the_layout(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    populate_all_sections(&engine);
    JuiBytes log = write_snapshot();
    JuiReplayEntry entry = state_entry(log);
    CHECK_EQ_U64(test, entry.kind, jui_replay_state);
    CHECK_EQ_U64(test, entry.bytes.length, populated_bytes());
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

static void a_held_press_keeps_what_it_meant(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    engine.meant = (JuiMeant){.place = {0, 1}, .told = {jui_row_none, 0}, .time = 5, .told_at = 6, .act = 7, .unseen = true};
    engine.focus.keyboard = jui_focus_opened;
    CHECK_EQ_U64(test, restore_snapshot_status(write_snapshot()), jui_snapshot_ok);
    CHECK_EQ_U64(test, twin.focus.keyboard, jui_focus_opened);
    CHECK_EQ_U64(test, jui_component_slot_id(&twin.tables, twin.meant.place.row), jui_component_slot_id(&engine.tables, 0));
    CHECK(test, twin.meant.place.item == 1 && twin.meant.told.row == jui_row_none);
    CHECK(test, twin.meant.time == 5 && twin.meant.told_at == 6 && twin.meant.act == 7 && twin.meant.unseen);
}

static void awaits_are_restored(ctest_t *test) {
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    const uint8_t path[] = "/run/busy";
    engine.awaits.entries[0] = (JuiAwait){.since = 1234, .component = slot_first, .item = 2, .length = sizeof path - 1, .flags = 1};
    memcpy(engine.awaits.entries[0].path, path, sizeof path - 1);
    engine.awaits.entries[1] = (JuiAwait){.since = 5678, .component = slot_second, .item = 0, .length = 0, .flags = 3};
    engine.awaits.count = 2;
    CHECK(test, restore_snapshot(write_snapshot()));
    CHECK_EQ_U64(test, twin.awaits.count, 2);
    CHECK_EQ_U64(test, twin.awaits.entries[0].component, slot_first);
    CHECK_EQ_U64(test, twin.awaits.entries[0].since, 1234);
    CHECK_EQ_U64(test, twin.awaits.entries[0].item, 2);
    CHECK_EQ_U64(test, twin.awaits.entries[0].flags, 1);
    CHECK_EQ_U64(test, twin.awaits.entries[0].length, sizeof path - 1);
    CHECK(test, memcmp(twin.awaits.entries[0].path, path, sizeof path - 1) == 0);
    CHECK_EQ_U64(test, twin.awaits.entries[1].since, 5678);
    CHECK_EQ_U64(test, twin.awaits.entries[1].flags, 3);
    engine.awaits.count = 0;
    CHECK(test, restore_snapshot(write_snapshot()));
    CHECK_EQ_U64(test, twin.awaits.count, 0);
}

CTEST_SUITE("snapshot_item_states",
            { "awaits_are_restored", awaits_are_restored },
            { "a_held_press_keeps_what_it_meant", a_held_press_keeps_what_it_meant },
            { "item_states_are_restored_in_order", item_states_are_restored_in_order },
            { "empty_item_states_clear_target", empty_item_states_clear_target },
            { "history_is_restored", history_is_restored },
            { "every_member_is_listed", every_member_is_listed },
            { "layout_marker_matches_the_layout", layout_marker_matches_the_layout },
            { "every_change_of_a_member_changes_the_marker", every_change_of_a_member_changes_the_marker },
            { "swapped_members_change_the_marker", swapped_members_change_the_marker },
            { "state_entry_has_the_parts_of_the_layout", state_entry_has_the_parts_of_the_layout },
            { "wrong_layout_marker_is_refused", wrong_layout_marker_is_refused },
            { "state_without_a_marker_is_another_layout", state_without_a_marker_is_another_layout },
            { "log_without_a_snapshot_is_malformed", log_without_a_snapshot_is_malformed },
            { "what_was_not_sent_is_said_after_a_restore", what_was_not_sent_is_said_after_a_restore })
