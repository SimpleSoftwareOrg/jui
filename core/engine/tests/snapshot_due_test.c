#include <string.h>

#include "core/snapshot/snapshot.h"
#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_note,
    letters = 160,
    rounds = 16,
    record_bytes = 1200,
    big_record = 4096,
    ring_eighth = jui_replay_ring_bytes / 8
};

static JuiEngine engine;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static uint8_t record[big_record];
static uint32_t written;

static void start(const char *variant) {
    static const uint32_t root[] = {slot_note};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_component(&engine, slot_note, "note", "TextField");
    kit_text(&engine, slot_note, "variant", variant);
    kit_bound(&engine, slot_note, "value", "/note");
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_viewport(&engine, 300, 200);
    jui_engine_frame(&engine);
    kit_click(&engine, 20, 10);
    jui_replay_init(&replay, 1);
    replay.boundaries = jui_replay_boundary_surface;
    jui_snapshot_frame(&engine, &replay);
    written = 1;
}

static void compose(const char *bytes) {
    static _Alignas(records_align) uint8_t buffer[128];
    uint32_t length = (uint32_t)strlen(bytes);
    RecordsWriter writer;
    records_writer_open(&writer, buffer, sizeof buffer, 0);
    RecordsText *text = records_writer_start(&writer, records_kind_text, RECORDS_NONE);
    text->phase = records_text_preedit;
    text->cursor_start = length;
    text->cursor_end = length;
    text->text = records_writer_tail(&writer, (const uint8_t *)bytes, length);
    (void)records_writer_finish(&writer);
    kit_raw(&engine, buffer, writer.used);
}

static void frame_after(uint32_t bytes) {
    bool noted = jui_replay_note_input(&replay, (JuiBytes){record, bytes});
    replay.lost = replay.lost || !noted;
    written += jui_snapshot_due(&engine, &replay) ? 1 : 0;
    jui_snapshot_frame(&engine, &replay);
}

static JuiSnapshotStatus found(void) {
    static JuiSnapshotState state;
    uint32_t offset = 0;
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    return jui_snapshot_find(log, &offset, &state);
}

static void a_long_text_never_loses_its_snapshot(ctest_t *test) {
    start("shortText");
    uint32_t whole = 0;
    for (uint32_t i = 0; i < letters; i++) {
        kit_type(&engine, "k");
        frame_after(record_bytes);
        whole += found() == jui_snapshot_ok ? 1 : 0;
    }
    CHECK_EQ_U64(test, whole, letters);
    CHECK(test, replay.header.dropped > letters / 2);
    CHECK(test, written > 2 && written < letters / rounds);
}

static void a_composition_is_not_cut_by_a_snapshot(ctest_t *test) {
    start("shortText");
    compose("ka");
    for (uint32_t i = 0; i < rounds; i++) {
        frame_after(big_record);
    }
    CHECK_EQ_U64(test, written, 1);
    kit_type(&engine, "ka");
    frame_after(record_bytes);
    CHECK_EQ_U64(test, written, 2);
    CHECK_EQ_U64(test, found(), jui_snapshot_ok);
}

static bool ring_holds(const char *word) {
    uint32_t length = jui_replay_export(&replay, log_bytes, sizeof log_bytes);
    uint32_t size = (uint32_t)strlen(word);
    bool held = false;
    for (uint32_t i = 0; i + size <= length; i++) {
        held = held || memcmp(log_bytes + i, word, size) == 0;
    }
    return held;
}

static void a_page_with_a_password_gets_them_with_stand_ins(ctest_t *test) {
    start("obscured");
    kit_type(&engine, "hunter");
    for (uint32_t i = 0; i < rounds; i++) {
        frame_after(big_record);
    }
    CHECK(test, written > 1);
    CHECK_EQ_U64(test, found(), jui_snapshot_ok);
    CHECK(test, ring_holds("xxxxxx") && !ring_holds("hunter"));
}

static void a_large_snapshot_is_not_written_with_every_frame(ctest_t *test) {
    start("shortText");
    replay.snapshot_bytes = jui_replay_ring_bytes;
    replay.since_snapshot = jui_replay_ring_bytes;
    CHECK(test, !jui_snapshot_due(&engine, &replay));
    replay.since_snapshot += ring_eighth + 1;
    CHECK(test, jui_snapshot_due(&engine, &replay));
}

CTEST_SUITE("snapshot_due",
            {"a_long_text_never_loses_its_snapshot", a_long_text_never_loses_its_snapshot},
            {"a_composition_is_not_cut_by_a_snapshot", a_composition_is_not_cut_by_a_snapshot},
            {"a_page_with_a_password_gets_them_with_stand_ins", a_page_with_a_password_gets_them_with_stand_ins},
            {"a_large_snapshot_is_not_written_with_every_frame", a_large_snapshot_is_not_written_with_every_frame})
