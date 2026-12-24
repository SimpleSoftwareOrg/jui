#include <stddef.h>
#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_first,
    slot_second,
    word_bytes = 4,
    head_words = 2,
    second_words = 3,
    slots = 2,
    kept_bytes = (slots * head_words + jui_kept_words + second_words) * word_bytes
};

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static void screen(JuiEngine *target) {
    static const uint32_t slots[] = {slot_first, slot_second};
    jui_engine_init(target);
    kit_create(target);
    kit_viewport(target, 400, 600);
    kit_component(target, slot_root, "root", "Column");
    kit_component(target, slot_first, "first", "Text");
    kit_component(target, slot_second, "second", "Text");
    kit_children(target, slot_root, slots, sizeof slots / sizeof slots[0]);
    jui_engine_frame(target);
}

static void populate(void) {
    engine.tables.kept[1].owner = jui_component_row(&engine.tables, slot_first);
    engine.tables.kept[1].item = jui_row_none;
    for (uint32_t i = 0; i < jui_kept_words; i++) {
        engine.tables.kept[1].words[i] = UINT32_MAX - i;
    }
    memset(&engine.tables.kept[3], 0, sizeof engine.tables.kept[3]);
    engine.tables.kept[3].owner = jui_component_row(&engine.tables, slot_second);
    engine.tables.kept[3].item = 6;
    engine.tables.kept[3].words[second_words - 1] = 5;
}

static JuiReplayEntry state_entry(void) {
    jui_replay_init(&replay, 1);
    bool whole = jui_snapshot_write(&engine, &replay);
    JuiBytes log = {log_bytes, whole ? jui_replay_export(&replay, log_bytes, sizeof log_bytes) : 0};
    uint32_t offset = 0;
    JuiReplayEntry entry = {0, {0, 0}};
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && entry.kind != jui_replay_state) {
        more = jui_replay_next(log, &offset, &entry);
    }
    return entry;
}

static void kept_words_are_restored(ctest_t *test) {
    screen(&engine);
    screen(&twin);
    populate();
    twin.tables.kept[2].owner = 1;
    twin.tables.kept[2].words[7] = 9;
    JuiReplayEntry entry = state_entry();
    CHECK_EQ_U64(test, jui_snapshot_apply(&twin, &entry), jui_snapshot_ok);
    CHECK(test, memcmp(twin.tables.kept, engine.tables.kept, sizeof twin.tables.kept) == 0);
}

static void a_page_without_kept_words_pays_nothing(ctest_t *test) {
    screen(&engine);
    uint32_t without = state_entry().bytes.length;
    populate();
    CHECK_EQ_U64(test, state_entry().bytes.length - without, kept_bytes);
}

static JuiSnapshotStatus with_length(const JuiReplayEntry *entry, uint32_t place, uint8_t length) {
    static _Alignas(8) uint8_t bytes[jui_replay_ring_bytes];
    memcpy(bytes, entry->bytes.bytes, entry->bytes.length);
    bytes[offsetof(JuiSnapshotState, kept_lengths) + place] = length;
    JuiReplayEntry changed = {entry->kind, {bytes, entry->bytes.length}};
    return jui_snapshot_apply(&twin, &changed);
}

static void damaged_kept_words_are_refused(ctest_t *test) {
    static const uint8_t lengths[] = {1, jui_kept_words + head_words + 1, UINT8_MAX / 2, UINT8_MAX};
    screen(&engine);
    screen(&twin);
    populate();
    JuiReplayEntry entry = state_entry();
    CHECK_EQ_U64(test, with_length(&entry, 1, jui_kept_words + head_words), jui_snapshot_ok);
    JuiKept before[jui_kept_cap];
    memcpy(before, twin.tables.kept, sizeof before);
    for (uint32_t i = 0; i < jui_kept_cap * sizeof lengths; i++) {
        CHECK_EQ_U64(test, with_length(&entry, i % jui_kept_cap, lengths[i / jui_kept_cap]), jui_snapshot_malformed);
    }
    CHECK_EQ_U64(test, with_length(&entry, 0, jui_kept_words + head_words), jui_snapshot_malformed);
    uint32_t whole = entry.bytes.length;
    for (uint32_t cut = 1; cut <= whole; cut++) {
        entry.bytes.length = whole - cut;
        CHECK_EQ_U64(test, jui_snapshot_apply(&twin, &entry), jui_snapshot_malformed);
    }
    CHECK(test, memcmp(before, twin.tables.kept, sizeof before) == 0);
}

CTEST_SUITE("snapshot_kept",
            { "kept_words_are_restored", kept_words_are_restored },
            { "a_page_without_kept_words_pays_nothing", a_page_without_kept_words_pays_nothing },
            { "damaged_kept_words_are_refused", damaged_kept_words_are_refused })
