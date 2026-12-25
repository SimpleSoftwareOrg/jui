#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"

enum {
    test_surface = 0,
    slot_root = 0,
    slot_first = 1,
    slot_second = 2
};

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
    return (JuiBytes){log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
}

static bool restore_snapshot(JuiBytes log) {
    uint32_t offset = 0;
    static JuiSnapshotState state;
    JuiSnapshotStatus status = jui_snapshot_find(log, &offset, &state);
    if (status != jui_snapshot_ok) {
        return false;
    }
    JuiReplayEntry entry;
    bool more = jui_replay_next(log, &offset, &entry);
    while (more && status == jui_snapshot_ok) {
        status = jui_snapshot_apply(&twin, &entry);
        more = entry.kind != jui_replay_state && jui_replay_next(log, &offset, &entry);
    }
    return status == jui_snapshot_ok;
}

static void seed_awaits(const uint8_t *path, uint32_t length) {
    engine.awaits.entries[0] = (JuiAwait){.since = 1234, .component = slot_first, .item = 2, .length = length & UINT8_MAX, .flags = 1};
    memcpy(engine.awaits.entries[0].path, path, length);
    engine.awaits.entries[1] = (JuiAwait){.since = 5678, .component = slot_second, .item = 0, .length = 0, .flags = 3};
    engine.awaits.count = 2;
}

static void check_restored_awaits(ctest_t *test, const uint8_t *path, uint32_t length) {
    CHECK_EQ_U64(test, twin.awaits.count, 2);
    CHECK_EQ_U64(test, twin.awaits.entries[0].component, slot_first);
    CHECK_EQ_U64(test, twin.awaits.entries[0].since, 1234);
    CHECK_EQ_U64(test, twin.awaits.entries[0].item, 2);
    CHECK_EQ_U64(test, twin.awaits.entries[0].flags, 1);
    CHECK_EQ_U64(test, twin.awaits.entries[0].length, length);
    CHECK(test, memcmp(twin.awaits.entries[0].path, path, length) == 0);
    CHECK_EQ_U64(test, twin.awaits.entries[1].since, 5678);
    CHECK_EQ_U64(test, twin.awaits.entries[1].flags, 3);
}

static void awaits_are_restored(ctest_t *test) {
    const uint8_t path[] = "/run/busy";
    next_sequence = 1;
    CHECK(test, add_surface(&engine));
    next_sequence = 1;
    CHECK(test, add_surface(&twin));
    seed_awaits(path, sizeof path - 1);
    CHECK(test, restore_snapshot(write_snapshot()));
    check_restored_awaits(test, path, sizeof path - 1);
    engine.awaits.count = 0;
    CHECK(test, restore_snapshot(write_snapshot()));
    CHECK_EQ_U64(test, twin.awaits.count, 0);
}

CTEST_SUITE("snapshot_awaits",
            { "awaits_are_restored", awaits_are_restored })
