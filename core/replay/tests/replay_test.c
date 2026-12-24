#include <string.h>

#include "core/replay/replay.h"
#include "ctest/ctest.h"

static JuiReplay replay;
static uint8_t exported[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];

static JuiBytes record_of(uint8_t *bytes, uint32_t length, uint8_t fill) {
    memset(bytes, fill, length);
    JuiBytes record = {bytes, length};
    return record;
}

static JuiBytes export_log(void) {
    JuiBytes log = {exported, jui_replay_export(&replay, exported, sizeof exported)};
    return log;
}

static void read_back(ctest_t *test, JuiBytes log);

static void entries_come_back_in_order(ctest_t *test) {
    static uint8_t bytes[40];
    jui_replay_init(&replay, 7);
    jui_replay_set_catalog(&replay, 1, 99);
    jui_replay_set_font(&replay, 0, 5);
    CHECK(test, jui_replay_note_input(&replay, record_of(bytes, 40, 3)));
    JuiReplayMessage message = {4, 10, 6};
    CHECK(test, jui_replay_note_message(&replay, &message));
    JuiReplayFrame frame = {0x1122334455667788u, jui_replay_boundary_action, 0};
    CHECK(test, jui_replay_note_frame(&replay, &frame));
    JuiBytes log = export_log();
    JuiReplayHeader header;
    CHECK(test, jui_replay_header(log, &header));
    CHECK_EQ_U64(test, header.build + header.catalogs[1] + header.fonts[0] + header.entries, 7 + 99 + 5 + 3);
    read_back(test, log);
}

static void tells_a_font_that_was_not_there_from_the_start(ctest_t *test) {
    jui_replay_init(&replay, 7);
    for (uint32_t slot = 0; slot < jui_replay_font_first; slot++) {
        CHECK(test, jui_replay_fonts_late(&replay.header));
        jui_replay_set_font(&replay, slot, slot + 1);
    }
    CHECK(test, !jui_replay_fonts_late(&replay.header));
}

static void read_back(ctest_t *test, JuiBytes log) {
    uint32_t offset = 0;
    JuiReplayEntry entry;
    CHECK(test, jui_replay_next(log, &offset, &entry));
    CHECK_EQ_U64(test, entry.kind * 1000 + entry.bytes.length, jui_replay_input * 1000 + 40);
    CHECK(test, jui_replay_next(log, &offset, &entry) && entry.kind == jui_replay_message);
    JuiReplayMessage back;
    memcpy(&back, entry.bytes.bytes, sizeof back);
    CHECK_EQ_U64(test, back.first, 10);
    CHECK(test, jui_replay_next(log, &offset, &entry) && entry.kind == jui_replay_frame);
    JuiReplayFrame seen;
    memcpy(&seen, entry.bytes.bytes, sizeof seen);
    CHECK_EQ_U64(test, seen.digest, 0x1122334455667788u);
    CHECK(test, !jui_replay_next(log, &offset, &entry));
}

static void a_full_ring_drops_the_oldest(ctest_t *test) {
    static uint8_t bytes[1000];
    jui_replay_init(&replay, 1);
    for (uint32_t i = 0; i < 200; i++) {
        CHECK(test, jui_replay_note_input(&replay, record_of(bytes, 1000, (uint8_t)i)));
    }
    JuiBytes log = export_log();
    JuiReplayHeader header;
    CHECK(test, jui_replay_header(log, &header));
    CHECK(test, header.dropped > 0);
    CHECK_EQ_U64(test, header.entries + header.dropped, 200);
    uint32_t offset = 0;
    uint32_t count = 0;
    uint8_t last = 0;
    JuiReplayEntry entry;
    while (jui_replay_next(log, &offset, &entry)) {
        last = entry.bytes.bytes[0];
        count++;
    }
    CHECK_EQ_U64(test, count, header.entries);
    CHECK_EQ_U64(test, last, 199);
    CHECK(test, log.length <= sizeof(JuiReplayHeader) + jui_replay_ring_bytes);
}

static void refuses_what_cannot_fit(ctest_t *test) {
    static uint8_t bytes[jui_replay_ring_bytes];
    jui_replay_init(&replay, 1);
    CHECK(test, !jui_replay_note_input(&replay, record_of(bytes, jui_replay_ring_bytes, 0)));
    CHECK_EQ_U64(test, jui_replay_export(&replay, exported, 8), 0);
    JuiBytes short_log = {exported, 8};
    JuiReplayHeader header;
    CHECK(test, !jui_replay_header(short_log, &header));
}

static void slices_join_to_the_export(ctest_t *test) {
    static uint8_t bytes[1000];
    static uint8_t joined[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
    jui_replay_init(&replay, 3);
    for (uint32_t i = 0; i < 90; i++) {
        CHECK(test, jui_replay_note_input(&replay, record_of(bytes, 700 + i, (uint8_t)i)));
    }
    JuiBytes log = export_log();
    CHECK_EQ_U64(test, jui_replay_size(&replay), log.length);
    uint32_t offset = 0;
    uint32_t count = 1;
    while (count > 0) {
        count = jui_replay_slice(&replay, offset, joined + offset, 777);
        offset += count;
    }
    CHECK_EQ_U64(test, offset, log.length);
    CHECK(test, memcmp(joined, log.bytes, log.length) == 0);
    CHECK_EQ_U64(test, jui_replay_slice(&replay, log.length + 5, joined, 64), 0);
}

static void a_restart_drops_all_and_asks_for_a_snapshot(ctest_t *test) {
    static uint8_t bytes[1000];
    jui_replay_init(&replay, 3);
    jui_replay_restart(&replay);
    CHECK_EQ_U64(test, replay.since_snapshot, 0);
    CHECK(test, jui_replay_note_input(&replay, record_of(bytes, 700, 1)));
    CHECK(test, jui_replay_note_input(&replay, record_of(bytes, 700, 2)));
    jui_replay_restart(&replay);
    CHECK_EQ_U64(test, replay.header.dropped, 2);
    CHECK_EQ_U64(test, replay.header.entries, 0);
    CHECK_EQ_U64(test, jui_replay_size(&replay), sizeof(JuiReplayHeader));
    CHECK_EQ_U64(test, replay.since_snapshot, jui_replay_ring_bytes);
}

static void log_append_is_a_protocol_record(ctest_t *test) {
    _Alignas(8) uint8_t bytes[sizeof(RecordsLogAppend)];
    RecordsHeader header = {sizeof bytes, records_kind_log_append, 12, 0};
    memset(bytes, 0, sizeof bytes);
    memcpy(bytes, &header, sizeof header);
    JuiBytes record = {bytes, sizeof bytes};
    jui_replay_init(&replay, 1);
    uint32_t used = jui_replay_size(&replay);
    CHECK(test, jui_replay_note_record(&replay, record));
    CHECK_EQ_U64(test, replay.pending.count, 1);
    CHECK_EQ_U64(test, replay.pending.first, 12);
    CHECK_EQ_U64(test, jui_replay_size(&replay), used);
}

CTEST_SUITE("replay",
            { "entries_come_back_in_order", entries_come_back_in_order },
            { "tells_a_font_that_was_not_there_from_the_start", tells_a_font_that_was_not_there_from_the_start },
            { "a_full_ring_drops_the_oldest", a_full_ring_drops_the_oldest },
            { "refuses_what_cannot_fit", refuses_what_cannot_fit },
            { "a_restart_drops_all_and_asks_for_a_snapshot", a_restart_drops_all_and_asks_for_a_snapshot },
            { "slices_join_to_the_export", slices_join_to_the_export },
            { "log_append_is_a_protocol_record", log_append_is_a_protocol_record })
