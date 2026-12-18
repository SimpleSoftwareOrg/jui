#include <sched.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "records/records.h"
#include "records/ring/ring.h"
#include "records/ring/tests/pair.h"

enum { record_bytes = 24, million = 1000000, batch_cap = 8, threaded_ring_bytes = 4096, reader_words = 128 };

typedef struct {
    RecordsRing ring;
    uint64_t storage[threaded_ring_bytes / sizeof(uint64_t)];
    uint64_t batch[batch_cap * record_bytes / sizeof(uint64_t)];
    uint64_t reader[reader_words];
    uint32_t next_expected;
    uint32_t wrong;
} Traffic;

static Traffic traffic;

static uint8_t *bytes_of(uint64_t *words) {
    void *view = words;
    return view;
}

static void put_commit(uint8_t *out, uint32_t sequence) {
    RecordsCommit commit;
    memset(&commit, 0, sizeof commit);
    commit.header.length = record_bytes;
    commit.header.kind = records_kind_commit;
    commit.header.sequence = sequence;
    commit.message = sequence;
    memcpy(out, &commit, sizeof commit);
}

static uint32_t commit_message(const uint8_t *record) {
    RecordsCommit commit;
    memcpy(&commit, record, sizeof commit);
    return commit.header.kind == records_kind_commit ? commit.message : UINT32_MAX;
}

static void init_needs_a_power_of_two(ctest_t *test) {
    CHECK(test, !records_ring_init(&traffic.ring, bytes_of(traffic.storage), 24));
    CHECK(test, !records_ring_init(&traffic.ring, bytes_of(traffic.storage), 0));
    CHECK(test, !records_ring_init(&traffic.ring, NULL, 64));
    CHECK(test, records_ring_init(&traffic.ring, bytes_of(traffic.storage), 4096));
    CHECK_EQ_U64(test, records_ring_writable(&traffic.ring), 4096);
    CHECK_EQ_U64(test, records_ring_readable(&traffic.ring), 0);
}

static void writes_are_all_or_nothing(ctest_t *test) {
    uint8_t *batch = bytes_of(traffic.batch);
    CHECK(test, records_ring_init(&traffic.ring, bytes_of(traffic.storage), 64));
    put_commit(batch, 1);
    put_commit(batch + record_bytes, 2);
    CHECK(test, records_ring_write(&traffic.ring, batch, 2 * record_bytes));
    CHECK(test, !records_ring_write(&traffic.ring, batch, record_bytes));
    CHECK(test, records_ring_write(&traffic.ring, batch, 0));
    CHECK_EQ_U64(test, records_ring_readable(&traffic.ring), 48);
    CHECK_EQ_U64(test, records_ring_writable(&traffic.ring), 16);
}

static void wrap_around_keeps_records(ctest_t *test) {
    uint8_t *batch = bytes_of(traffic.batch);
    uint8_t *reader = bytes_of(traffic.reader);
    CHECK(test, records_ring_init(&traffic.ring, bytes_of(traffic.storage), 64));
    uint32_t wrong = 0;
    for (uint32_t sequence = 1; sequence < 200; sequence += 2) {
        put_commit(batch, sequence);
        put_commit(batch + record_bytes, sequence + 1);
        bool written = records_ring_write(&traffic.ring, batch, 2 * record_bytes);
        uint32_t length = records_ring_read(&traffic.ring, reader, sizeof traffic.reader);
        wrong += written && length == 2 * record_bytes ? 0 : 1;
        wrong += commit_message(reader) == sequence && commit_message(reader + record_bytes) == sequence + 1 ? 0 : 1;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void reads_stop_at_record_boundaries(ctest_t *test) {
    uint8_t *batch = bytes_of(traffic.batch);
    uint8_t *reader = bytes_of(traffic.reader);
    CHECK(test, records_ring_init(&traffic.ring, bytes_of(traffic.storage), 128));
    for (uint32_t i = 0; i < 3; i++) {
        put_commit(batch + i * record_bytes, i + 7);
    }
    CHECK(test, records_ring_write(&traffic.ring, batch, 3 * record_bytes));
    CHECK_EQ_U64(test, records_ring_read(&traffic.ring, reader, 50), 48);
    CHECK_EQ_U64(test, records_ring_readable(&traffic.ring), 24);
    CHECK_EQ_U64(test, records_ring_read(&traffic.ring, reader, 16), 0);
    CHECK_EQ_U64(test, records_ring_read(&traffic.ring, reader, 24), 24);
    CHECK_EQ_U64(test, commit_message(reader), 9);
    CHECK_EQ_U64(test, traffic.ring.dropped, 0);
}

static void broken_records_are_dropped(ctest_t *test) {
    uint8_t *batch = bytes_of(traffic.batch);
    uint8_t *reader = bytes_of(traffic.reader);
    CHECK(test, records_ring_init(&traffic.ring, bytes_of(traffic.storage), 128));
    put_commit(batch, 1);
    memset(batch + record_bytes, 0x5a, 16);
    CHECK(test, records_ring_write(&traffic.ring, batch, record_bytes + 16));
    CHECK_EQ_U64(test, records_ring_read(&traffic.ring, reader, sizeof traffic.reader), 24);
    CHECK_EQ_U64(test, records_ring_read(&traffic.ring, reader, sizeof traffic.reader), 0);
    CHECK_EQ_U64(test, traffic.ring.dropped, 16);
    CHECK_EQ_U64(test, records_ring_readable(&traffic.ring), 0);
    CHECK_EQ_U64(test, records_ring_read_bytes(&traffic.ring, reader, 8), 0);
}

static void *produce(void *argument) {
    Traffic *shared = argument;
    uint8_t *batch = bytes_of(shared->batch);
    for (uint32_t sequence = 0; sequence < million;) {
        uint32_t count = 1 + sequence % batch_cap;
        count = million - sequence < count ? million - sequence : count;
        for (uint32_t i = 0; i < count; i++) {
            put_commit(batch + i * record_bytes, sequence + i);
        }
        while (!records_ring_write(&shared->ring, batch, count * record_bytes)) {
            (void)sched_yield();
        }
        sequence += count;
    }
    return NULL;
}

static void consume(Traffic *shared) {
    uint8_t *reader = bytes_of(shared->reader);
    while (shared->next_expected < million) {
        uint32_t length = records_ring_read(&shared->ring, reader, sizeof shared->reader);
        for (uint32_t offset = 0; offset < length; offset += record_bytes) {
            shared->wrong += commit_message(reader + offset) == shared->next_expected ? 0 : 1;
            shared->next_expected++;
        }
        if (length == 0) {
            (void)sched_yield();
        }
    }
}

static void *consume_thread(void *argument) {
    consume(argument);
    return NULL;
}

static void threads_move_a_million_records(ctest_t *test) {
    CHECK(test, records_ring_init(&traffic.ring, bytes_of(traffic.storage), threaded_ring_bytes));
    traffic.next_expected = 0;
    traffic.wrong = 0;
    CHECK(test, pair_run(produce, consume_thread, &traffic));
    CHECK_EQ_U64(test, traffic.next_expected, million);
    CHECK_EQ_U64(test, traffic.wrong, 0);
    CHECK_EQ_U64(test, traffic.ring.dropped, 0);
}

CTEST_SUITE("ring",
            {"init_needs_a_power_of_two", init_needs_a_power_of_two},
            {"writes_are_all_or_nothing", writes_are_all_or_nothing},
            {"wrap_around_keeps_records", wrap_around_keeps_records},
            {"reads_stop_at_record_boundaries", reads_stop_at_record_boundaries},
            {"broken_records_are_dropped", broken_records_are_dropped},
            {"threads_move_a_million_records", threads_move_a_million_records})
