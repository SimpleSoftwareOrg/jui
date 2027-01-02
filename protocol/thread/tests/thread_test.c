#include <sched.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "protocol/protocol.h"
#include "protocol/thread/thread.h"
#include "records/records.h"
#include "records/ring/ring.h"
#include "records/ring/tests/pair.h"

enum {
    json_ring_bytes = 16384,
    records_ring_bytes = 65536,
    actions_ring_bytes = 4096,
    reply_ring_bytes = 16384,
    reader_bytes = 65536,
    stream_cap = 1048576,
    step_limit = 100000,
    wait_limit = 10000000
};

typedef struct {
    ProtocolThread thread;
    uint64_t json_storage[json_ring_bytes / sizeof(uint64_t)];
    uint64_t records_storage[records_ring_bytes / sizeof(uint64_t)];
    uint64_t actions_storage[actions_ring_bytes / sizeof(uint64_t)];
    uint64_t reply_storage[reply_ring_bytes / sizeof(uint64_t)];
    uint64_t reader[reader_bytes / sizeof(uint64_t)];
    uint64_t outgoing[actions_ring_bytes / sizeof(uint64_t)];
    char reply[reply_ring_bytes];
    uint32_t reply_used;
    char stream[stream_cap];
    uint32_t stream_used;
    uint32_t stream_sent;
    uint32_t commits;
    uint32_t go_slot;
    _Atomic bool stop;
    bool smoke_passed;
} Bench;

static Bench bench;

static const char surface_text[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\"}}\n";
static const char components_text[] =
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"root\",\"component\":\"Column\","
    "\"children\":[\"go\"]},{\"id\":\"go\",\"component\":\"Button\",\"action\":{\"event\":{\"name\":\"press\"}}}]}}\n";
static const char expected_action[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"press\",\"surfaceId\":\"main\",\"sourceComponentId\":\"go\","
                                      "\"timestamp\":\"1970-01-01T00:00:00.000Z\",\"context\":{}}}\n";

static uint8_t *bytes_of(uint64_t *words) {
    void *view = words;
    return view;
}

static bool bench_open(void) {
    ProtocolThread *thread = &bench.thread;
    bool rings = records_ring_init(&thread->json_in, bytes_of(bench.json_storage), json_ring_bytes) &&
                 records_ring_init(&thread->records_out, bytes_of(bench.records_storage), records_ring_bytes) &&
                 records_ring_init(&thread->actions_in, bytes_of(bench.actions_storage), actions_ring_bytes) &&
                 records_ring_init(&thread->json_out, bytes_of(bench.reply_storage), reply_ring_bytes);
    ProtocolConfig config = {false, NULL, 0};
    bench.stream_used = 0;
    bench.stream_sent = 0;
    bench.reply_used = 0;
    bench.commits = 0;
    bench.go_slot = RECORDS_NONE;
    atomic_store(&bench.stop, false);
    bench.smoke_passed = false;
    return protocol_thread_open(thread, &config) && rings;
}

static void stream_put(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (bench.stream_used + length < sizeof bench.stream) {
        memcpy(bench.stream + bench.stream_used, text, length);
        bench.stream_used += length;
    }
}

static void send_stream(void) {
    uint32_t room = records_ring_writable(&bench.thread.json_in);
    uint32_t left = bench.stream_used - bench.stream_sent;
    uint32_t batch = left < room ? left : room;
    if (records_ring_write(&bench.thread.json_in, (const uint8_t *)bench.stream + bench.stream_sent, batch)) {
        bench.stream_sent += batch;
    }
}

static void note_record(const uint8_t *record) {
    const void *view = record;
    const RecordsHeader *header = view;
    const RecordsComponent *component = view;
    bench.commits += header->kind == records_kind_commit ? 1 : 0;
    bool named = header->kind == records_kind_component && component->component_id.length == 2 &&
                 memcmp(records_span_bytes(header, component->component_id), "go", 2) == 0;
    bench.go_slot = named ? component->component : bench.go_slot;
}

static bool take_records(void) {
    const uint8_t *reader = bytes_of(bench.reader);
    uint32_t length = records_ring_read(&bench.thread.records_out, bytes_of(bench.reader), reader_bytes);
    for (uint32_t offset = 0; offset < length;) {
        note_record(reader + offset);
        offset += records_check(reader + offset, length - offset);
    }
    uint32_t got = records_ring_read_bytes(&bench.thread.json_out, (uint8_t *)bench.reply + bench.reply_used, reply_ring_bytes - bench.reply_used);
    bench.reply_used += got;
    return length > 0 || got > 0;
}

static uint32_t run_steps(void) {
    uint32_t steps = 0;
    bool busy = true;
    while (busy && steps < step_limit) {
        send_stream();
        bool stepped = protocol_thread_step(&bench.thread);
        bool taken = take_records();
        busy = stepped || taken || bench.stream_sent < bench.stream_used;
        steps++;
    }
    return steps;
}

static bool send_press(uint32_t component) {
    static RecordsProgramWriter program;
    static uint8_t payload[128];
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program, records_op_string, (const uint8_t *)"press", 5);
    records_program_text(&program, records_op_string, (const uint8_t *)"context", 7);
    records_program_emit(&program, records_op_object, 0, 0);
    records_program_emit(&program, records_op_object, 2, 0);
    uint32_t length = records_program_finish(&program, payload, sizeof payload);
    RecordsWriter writer;
    records_writer_open(&writer, bytes_of(bench.outgoing), sizeof bench.outgoing, 1);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, 0);
    action->surface = 0;
    action->component = component;
    action->payload = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    return records_ring_write(&bench.thread.actions_in, bytes_of(bench.outgoing), writer.used);
}

static void step_turns_json_into_records(ctest_t *test) {
    CHECK(test, bench_open());
    stream_put(surface_text);
    stream_put(components_text);
    CHECK(test, run_steps() < step_limit);
    CHECK_EQ_U64(test, bench.commits, 2);
    CHECK(test, bench.go_slot != RECORDS_NONE);
    CHECK(test, !protocol_thread_step(&bench.thread));
    CHECK_EQ_U64(test, bench.reply_used, 0);
}

static void step_answers_actions_and_errors(ctest_t *test) {
    CHECK(test, bench_open());
    stream_put(surface_text);
    stream_put(components_text);
    CHECK(test, run_steps() < step_limit);
    CHECK(test, send_press(bench.go_slot));
    CHECK(test, run_steps() < step_limit);
    CHECK_EQ_MEM(test, bench.reply, bench.reply_used, expected_action, strlen(expected_action));
    bench.reply_used = 0;
    stream_put("[1]\n");
    CHECK(test, run_steps() < step_limit);
    CHECK(test, bench.reply_used > 0 && memcmp(bench.reply, "{\"version\":\"1.0\",\"error\":", 25) == 0);
}

static void small_rings_lose_nothing(ctest_t *test) {
    CHECK(test, bench_open());
    stream_put(surface_text);
    for (uint32_t message = 0; message < 300; message++) {
        stream_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[");
        for (uint32_t i = 0; i < 40; i++) {
            stream_put(i == 0 ? "{\"id\":\"c" : ",{\"id\":\"c");
            char digits[3] = {(char)('0' + i / 10), (char)('0' + i % 10), 0};
            stream_put(digits);
            stream_put("\",\"component\":\"T\",\"t\":\"some text\"}");
        }
        stream_put("]}}\n");
    }
    CHECK(test, bench.stream_used > 4 * json_ring_bytes);
    CHECK(test, run_steps() < step_limit);
    CHECK_EQ_U64(test, bench.commits, 301);
    CHECK_EQ_U64(test, bench.thread.protocol.errors, 0);
}

static void *protocol_body(void *argument) {
    Bench *shared = argument;
    protocol_thread_run(&shared->thread, &shared->stop);
    return NULL;
}

static void wait_for(bool (*done)(void)) {
    for (uint32_t turn = 0; turn < wait_limit && !done(); turn++) {
        send_stream();
        if (!take_records()) {
            (void)sched_yield();
        }
    }
}

static bool interface_seen(void) {
    return bench.commits == 2 && bench.go_slot != RECORDS_NONE;
}

static bool reply_seen(void) {
    return bench.reply_used >= strlen(expected_action);
}

static void *client_body(void *argument) {
    Bench *shared = argument;
    wait_for(interface_seen);
    bool pressed = interface_seen() && send_press(shared->go_slot);
    wait_for(reply_seen);
    shared->smoke_passed = pressed && shared->reply_used == strlen(expected_action) &&
                           memcmp(shared->reply, expected_action, shared->reply_used) == 0;
    atomic_store_explicit(&shared->stop, true, memory_order_release);
    return NULL;
}

static void threads_run_the_protocol(ctest_t *test) {
    CHECK(test, bench_open());
    stream_put(surface_text);
    stream_put(components_text);
    CHECK(test, pair_run(protocol_body, client_body, &bench));
    CHECK(test, bench.smoke_passed);
}

CTEST_SUITE("thread",
            {"step_turns_json_into_records", step_turns_json_into_records},
            {"step_answers_actions_and_errors", step_answers_actions_and_errors},
            {"small_rings_lose_nothing", small_rings_lose_nothing},
            {"threads_run_the_protocol", threads_run_the_protocol})
