#define _GNU_SOURCE 1

#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/transport/tests/server.h"
#include "platform/linux/transport/tools/describe.h"
#include "platform/linux/transport/transport.h"
#include "records/records.h"

enum {
    text_bytes = 1048576,
    pump_deadline_milliseconds = 8000,
    pump_after_timeout_milliseconds = 50,
    pump_poll_milliseconds = 20,
    milliseconds_per_second = 1000,
    nanoseconds_per_millisecond = 1000000,
    retry_first = 100000,
    retry_cap = 400000,
    open_timeout = 2000000,
    big_lines = 4000,
    big_value = 1000,
    big_bytes = 8388608,
    wrong_lines = 1000
};

typedef struct {
    uint32_t accepted;
    uint32_t used;
    uint32_t pending_left;
    uint32_t records_waiting;
    uint32_t state;
    uint32_t failures;
    uint32_t sessions;
    uint32_t actions_sent;
    uint32_t actions_failed;
    uint32_t stream_phase;
    uint32_t stream_in_start;
    uint32_t stream_in_used;
    uint32_t stream_out_sent;
    uint32_t stream_out_used;
    uint32_t action_phase;
    uint32_t action_in_start;
    uint32_t action_in_used;
    uint32_t action_out_sent;
    uint32_t action_out_used;
} PumpProgress;

static Transport transport;
static TestServer server;
static TestServer action_server;
static TransportConfig config;
static DescribeLine line;
static char stream_url[128];
static char action_url[128];
static char text[text_bytes];
static uint32_t text_used;
static uint32_t record_count;
static uint64_t now;
static bool draining;
static bool fresh;
static uint32_t want_accepts;
static uint32_t left_out;
static uint32_t posted;
static char big[big_bytes];
static TestFrame frame;

static const char create_line[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"root\",\"component\":\"Column\","
    "\"children\":[\"title\"]},{\"id\":\"title\",\"component\":\"Text\",\"text\":\"Caf\xc3\xa9\",\"action\":{\"event\":{\"name\":\"press\"}}}]}}\n";
static const char data_line[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/n\",\"value\":5}}\n";

static const char split_second_head[] =
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"root\",\"component\":\"Column\","
    "\"children\":[\"title\"]},{\"id\":\"title\",\"component\":\"Text\",\"text\":\"Split";
static const char split_second_tail[] = " session\"}]}}\n";

static const char create_records[] =
    "catalog 0 ''\ncreate 0 'main' ''\ncomponent 0 0 'root' 'Column'\nchildren 0 0 'children' 1\ncomponent 0 1 'title' 'Text'\n"
    "property 0 1 'text' 'Caf\xc3\xa9'\nproperty 0 1 'action' program\ncommit 0\n";
static const char data_records[] = "write 0 '/n' 5\ncommit 1\n";

static const char action_json[] =
    "{\"version\":\"1.0\",\"action\":{\"name\":\"press\",\"surfaceId\":\"main\",\"sourceComponentId\":\"title\","
    "\"timestamp\":\"1970-01-01T00:00:01.000Z\",\"context\":{}}}\n";

static void append(const char *piece, uint32_t length) {
    if (text_used + length + 1 < text_bytes) {
        memcpy(text + text_used, piece, length);
        text_used += length;
        text[text_used] = 0;
    }
}

static bool drain(void) {
    uint32_t length = 0;
    const uint8_t *bytes = transport_records(&transport, &length);
    uint32_t place = 0;
    while (place < length) {
        uint32_t size = describe_record(bytes + place, length - place, &line);
        if (size == 0) {
            break;
        }
        append(line.text, line.length);
        append("\n", 1);
        record_count++;
        place += size;
    }
    transport_records_drained(&transport, place);
    return place > 0;
}

static PumpProgress pump_progress(void) {
    uint32_t waiting = 0;
    (void)transport_records(&transport, &waiting);
    const TransportStatus *current_status = transport_status(&transport);
    return (PumpProgress){
        server.accepted,
        server.used,
        server.pending_left,
        waiting,
        current_status->state,
        current_status->failures,
        current_status->sessions,
        current_status->actions_sent,
        current_status->actions_failed,
        transport.stream.phase,
        transport.stream.in_start,
        transport.stream.in_used,
        transport.stream.out_sent,
        transport.stream.out_used,
        transport.action.phase,
        transport.action.in_start,
        transport.action.in_used,
        transport.action.out_sent,
        transport.action.out_used,
    };
}

static bool same_progress(const PumpProgress *before, const PumpProgress *after) {
    return memcmp(before, after, sizeof *before) == 0;
}

static void pump_sleep(void) {
    struct timespec pause = {0, pump_poll_milliseconds * nanoseconds_per_millisecond};
    (void)nanosleep(&pause, NULL);
}

static void pump_once(void) {
    struct pollfd watched[4];
    uint32_t count = transport_descriptors(&transport, watched, 2);
    watched[count] = (struct pollfd){server.listener, POLLIN, 0};
    watched[count + 1] = (struct pollfd){server.peer, server.pending_left > 0 ? POLLIN | POLLOUT : POLLIN, 0};
    int ready = poll(watched, count + 2, fresh ? 0 : pump_poll_milliseconds);
    PumpProgress before = pump_progress();
    transport_step(&transport, now);
    server_poll(&server);
    fresh = draining && drain();
    if (fresh) {
        transport_step(&transport, now);
    }
    PumpProgress after = pump_progress();
    if (ready != 0 && !fresh && same_progress(&before, &after)) {
        pump_sleep();
    }
}

static bool monotonic_milliseconds(uint64_t *milliseconds) {
    struct timespec moment;
    if (clock_gettime(CLOCK_MONOTONIC, &moment) != 0 || moment.tv_sec < 0 || moment.tv_nsec < 0) {
        return false;
    }
    uint64_t seconds = (uint64_t)moment.tv_sec;
    uint64_t nanoseconds = (uint64_t)moment.tv_nsec;
    *milliseconds = seconds * milliseconds_per_second + nanoseconds / nanoseconds_per_millisecond;
    return true;
}

static bool pump_until(bool (*done)(void)) {
    static uint64_t limit_milliseconds = pump_deadline_milliseconds;
    uint64_t begun = 0;
    if (!monotonic_milliseconds(&begun)) {
        return done();
    }
    for (;;) {
        if (done()) {
            return true;
        }
        uint64_t current = 0;
        if (!monotonic_milliseconds(&current) || current - begun >= limit_milliseconds) {
            if (done()) {
                return true;
            }
            limit_milliseconds = pump_after_timeout_milliseconds;
            return false;
        }
        pump_once();
    }
}

static const TransportStatus *status(void) {
    return transport_status(&transport);
}

static bool got_head(void) {
    return server.accepted >= want_accepts && server_head_length(&server) > 0;
}

static void next_connection(void) {
    want_accepts = server.accepted + 1;
    now = status()->retry_at > now ? status()->retry_at : now;
}

static bool ended(void) {
    return status()->state == transport_state_ended;
}

static bool opened(void) {
    return status()->state == transport_state_open;
}

static bool failed_once(void) {
    return status()->failures >= 1;
}

static bool failed_twice(void) {
    return status()->failures >= 2;
}

static bool failed_thrice(void) {
    return status()->failures >= 3;
}

static bool waiting_again(void) {
    return status()->state == transport_state_waiting;
}

static bool hello_text(void) {
    return text_used > 0;
}

static bool start(const char *scheme, const char *path, bool actions) {
    now = 1000000;
    text_used = 0;
    text[0] = 0;
    record_count = 0;
    draining = true;
    fresh = false;
    want_accepts = 1;
    bool listening = server_open(&server);
    snprintf(stream_url, sizeof stream_url, "%s://127.0.0.1:%u%s", scheme, server.port, path);
    snprintf(action_url, sizeof action_url, "http://127.0.0.1:%u/actions", server.port);
    memset(&config, 0, sizeof config);
    config.stream_url = stream_url;
    config.action_url = actions ? action_url : NULL;
    config.retry_first_microseconds = retry_first;
    config.retry_cap_microseconds = retry_cap;
    config.open_timeout_microseconds = open_timeout;
    bool opened_now = transport_open(&transport, &config);
    drain();
    return listening && opened_now && strcmp(text, "hello\n") == 0;
}

static void say_length(const char *body, uint32_t length) {
    char head[128];
    snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Type: application/jsonl\r\nContent-Length: %u\r\n\r\n", length);
    server_say(&server, head);
    server_send(&server, body, length);
}

static void say_chunk(const char *body, uint32_t length) {
    char size[32];
    snprintf(size, sizeof size, "%x\r\n", length);
    server_say(&server, size);
    server_send(&server, body, length);
    server_say(&server, "\r\n");
    pump_once();
}

static const char *expect_session(void) {
    static char expected[4096];
    snprintf(expected, sizeof expected, "hello\n%s%s", create_records, data_records);
    return expected;
}

static void accept_matches_the_rfc(ctest_t *test) {
    uint8_t accept[transport_accept_bytes];
    transport_websocket_accept((const uint8_t *)"dGhlIHNhbXBsZSBub25jZQ==", accept);
    CHECK_EQ_MEM(test, accept, sizeof accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", transport_accept_bytes);
    transport_websocket_accept((const uint8_t *)"x3JJHMbDL1EzLkh9GBhXDw==", accept);
    CHECK_EQ_MEM(test, accept, sizeof accept, "HSmrc0sMlYUkAGmm5OPpG2HaGWk=", transport_accept_bytes);
}

static bool opens(const char *stream, const char *action) {
    memset(&config, 0, sizeof config);
    config.stream_url = stream;
    config.action_url = action;
    bool result = transport_open(&transport, &config);
    transport_close(&transport);
    return result;
}

static bool opens_with_error(const char *stream, const char *action, uint32_t *error) {
    memset(&config, 0, sizeof config);
    config.stream_url = stream;
    config.action_url = action;
    bool result = transport_open(&transport, &config);
    *error = status()->error;
    transport_close(&transport);
    return result;
}

static void urls_parse_or_refuse(ctest_t *test) {
    CHECK(test, opens("http://localhost/till.jsonl", NULL));
    CHECK(test, opens("http://127.0.0.1:8040", ""));
    CHECK(test, opens("ws://[::1]:9/stream?a=b", NULL));
    CHECK(test, opens("http://agent:65535/x", "http://agent:65535/x/actions"));
    CHECK(test, !opens("https://agent/x", NULL));
    CHECK(test, !opens("wss://agent/x", NULL));
    CHECK(test, !opens("http:///x", NULL));
    CHECK(test, !opens("http://agent:0/x", NULL));
    CHECK(test, !opens("http://agent:65536/x", NULL));
    CHECK(test, !opens("http://agent:8a/x", NULL));
    CHECK(test, !opens("http://user@agent/x", NULL));
    CHECK(test, !opens("http://agent/a b", NULL));
    CHECK(test, !opens("http://[::1/x", NULL));
    CHECK(test, !opens("http://agent/x", "ws://agent/actions"));
    CHECK(test, !opens(NULL, NULL));
    CHECK_EQ_U64(test, status()->state, transport_state_ended);
    char exact[128];
    char longer[128];
    memset(exact, 'a', sizeof exact);
    memcpy(exact, "unix:/", 6);
    exact[5 + transport_unix_path_max] = 0;
    memcpy(longer, exact, sizeof exact);
    longer[5 + transport_unix_path_max] = 'a';
    longer[6 + transport_unix_path_max] = 0;
    uint32_t error = transport_error_none;
    CHECK(test, opens_with_error(exact, NULL, &error));
    CHECK_EQ_U64(test, error, transport_error_none);
    CHECK(test, !opens_with_error("unix:", NULL, &error));
    CHECK_EQ_U64(test, error, transport_error_path);
    CHECK(test, !opens_with_error("unix:relative/sock", NULL, &error));
    CHECK_EQ_U64(test, error, transport_error_path);
    CHECK(test, !opens_with_error(longer, NULL, &error));
    CHECK_EQ_U64(test, error, transport_error_path);
    CHECK_EQ_STR(test, transport_error_name(transport_error_path), "path");
}

static void http_content_length(ctest_t *test) {
    CHECK(test, start("http", "/till.jsonl", false));
    CHECK(test, pump_until(got_head));
    char host[64];
    snprintf(host, sizeof host, "Host: 127.0.0.1:%u\r\n", server.port);
    CHECK(test, server_has(&server, "GET /till.jsonl HTTP/1.1\r\n"));
    CHECK(test, server_has(&server, host));
    CHECK(test, server_has(&server, "Accept: application/jsonl\r\n"));
    snprintf(big, sizeof big, "%s%s", create_line, data_line);
    say_length(big, (uint32_t)strlen(big));
    CHECK(test, pump_until(ended));
    CHECK_EQ_STR(test, text, expect_session());
    CHECK_EQ_U64(test, status()->sessions, 1);
    CHECK_EQ_U64(test, status()->http_status, 200);
    CHECK_EQ_U64(test, status()->error, transport_error_none);
    CHECK_EQ_U64(test, transport_descriptors(&transport, (struct pollfd[2]){{0}}, 2), 0);
    server_close(&server);
}

static void http_chunked_edges(ctest_t *test) {
    CHECK(test, start("http", "/s", false));
    CHECK(test, pump_until(got_head));
    server_say(&server, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");
    uint32_t accent = (uint32_t)(strstr(create_line, "\xc3") - create_line) + 1;
    uint32_t create = (uint32_t)strlen(create_line);
    say_chunk(create_line, 10);
    say_chunk(create_line + 10, accent - 10);
    say_chunk(create_line + accent, create - accent - 5);
    snprintf(big, sizeof big, "%s%s", create_line + create - 5, data_line);
    server_say(&server, "3");
    pump_once();
    server_say(&server, "a;ext=1\r\n");
    server_send(&server, big, 0x3a);
    server_say(&server, "\r\n");
    pump_once();
    say_chunk(big + 0x3a, (uint32_t)strlen(big) - 0x3a);
    server_say(&server, "0\r\nX-Trailer: yes\r\n\r\n");
    CHECK(test, pump_until(ended));
    CHECK_EQ_STR(test, text, expect_session());
    server_close(&server);
}

static void http_close_delimited(ctest_t *test) {
    CHECK(test, start("http", "/s", false));
    CHECK(test, pump_until(got_head));
    server_say(&server, "HTTP/1.1 200 OK\r\n\r\n");
    server_say(&server, create_line);
    server_send(&server, data_line, (uint32_t)strlen(data_line) - 1);
    pump_once();
    server_hang_up(&server);
    CHECK(test, pump_until(ended));
    CHECK_EQ_STR(test, text, expect_session());
    CHECK_EQ_U64(test, status()->failures, 0);
    server_close(&server);
}

static void http_failure_retries(ctest_t *test) {
    CHECK(test, start("http", "/missing", false));
    CHECK(test, pump_until(got_head));
    server_say(&server, "HTTP/1.1 404 Not Found\r\nContent-Length: 2\r\n\r\nno");
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->state, transport_state_waiting);
    CHECK_EQ_U64(test, status()->error, transport_error_status);
    CHECK_EQ_U64(test, status()->http_status, 404);
    CHECK_EQ_U64(test, status()->retry_at, now + retry_first);
    CHECK_EQ_U64(test, transport_wake_at(&transport), now + retry_first);
    CHECK_EQ_STR(test, transport_error_name(status()->error), "status");
    pump_once();
    CHECK_EQ_U64(test, server.accepted, 1);
    next_connection();
    CHECK(test, pump_until(got_head));
    CHECK_EQ_U64(test, server.accepted, 2);
    server_say(&server, "HTTP/1.1 200 OK\r\nTransfer-Encoding: gzip\r\n\r\n");
    CHECK(test, pump_until(failed_twice));
    CHECK_EQ_U64(test, status()->error, transport_error_head);
    CHECK_EQ_U64(test, status()->retry_at, now + 2 * retry_first);
    CHECK_EQ_STR(test, text, "hello\n");
    server_close(&server);
}

static bool pong_seen(void) {
    return server_read_frame(&server, &frame);
}

static bool records_at_least_eleven(void) {
    return record_count >= 11;
}

static void websocket_frames(ctest_t *test) {
    CHECK(test, start("ws", "/stream", false));
    CHECK(test, pump_until(got_head));
    CHECK(test, server_has(&server, "GET /stream HTTP/1.1\r\n"));
    CHECK(test, server_has(&server, "Upgrade: websocket\r\n"));
    CHECK(test, server_has(&server, "Sec-WebSocket-Version: 13\r\n"));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK_EQ_U64(test, status()->http_status, 101);
    uint32_t accent = (uint32_t)(strstr(create_line, "\xc3") - create_line) + 1;
    uint32_t create = (uint32_t)strlen(create_line);
    CHECK(test, server_frame(&server, 1, false, create_line, 30));
    CHECK(test, server_frame(&server, 9, true, "hi", 2));
    CHECK(test, server_frame(&server, 0, false, create_line + 30, accent - 30));
    CHECK(test, server_frame(&server, 0, true, create_line + accent, create - accent - 1));
    CHECK(test, pump_until(pong_seen));
    CHECK_EQ_U64(test, frame.opcode, 10);
    CHECK(test, frame.masked && frame.final);
    CHECK_EQ_MEM(test, frame.payload, frame.length, "hi", 2);
    snprintf(big, sizeof big, "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/n\",\"value\":\"%0200d\"}}", 7);
    CHECK(test, server_frame(&server, 1, true, big, (uint32_t)strlen(big)));
    CHECK(test, pump_until(records_at_least_eleven));
    CHECK(test, strstr(text, "write 0 '/n' '00000") != NULL);
    CHECK(test, server_frame(&server, 8, true, "\x03\xe8", 2));
    CHECK(test, pump_until(ended));
    CHECK(test, pump_until(pong_seen));
    CHECK_EQ_U64(test, frame.opcode, 8);
    CHECK_EQ_MEM(test, frame.payload, frame.length, "\x03\xe8", 2);
    CHECK_EQ_U64(test, status()->failures, 0);
    server_close(&server);
}

static void reconnect_and_handshake(void) {
    next_connection();
    if (pump_until(got_head)) {
        server_handshake(&server);
    }
    pump_until(opened);
}

static void websocket_refuses_bad_frames(ctest_t *test) {
    static const uint8_t masked[] = {0x81, 0x82, 1, 2, 3, 4, 'h' ^ 1, 'i' ^ 2};
    CHECK(test, start("ws", "/stream", false));
    reconnect_and_handshake();
    CHECK(test, opened());
    server_send(&server, masked, sizeof masked);
    CHECK(test, pump_until(waiting_again));
    CHECK_EQ_U64(test, status()->error, transport_error_frame);
    reconnect_and_handshake();
    CHECK(test, opened());
    CHECK(test, server_frame(&server, 2, true, "{}", 2));
    CHECK(test, pump_until(waiting_again));
    CHECK_EQ_U64(test, status()->error, transport_error_frame);
    next_connection();
    CHECK(test, pump_until(got_head));
    server_say(&server, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                        "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n");
    CHECK(test, pump_until(failed_thrice));
    CHECK_EQ_U64(test, status()->error, transport_error_handshake);
    CHECK_EQ_U64(test, status()->retry_at, now + retry_cap);
    CHECK_EQ_U64(test, status()->sessions, 2);
    server_close(&server);
}

static bool create_committed(void) {
    return strstr(text, "commit 0\n") != NULL;
}

static void disconnect_starts_a_new_session(ctest_t *test) {
    CHECK(test, start("http", "/s", false));
    CHECK(test, pump_until(got_head));
    server_say(&server, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");
    say_chunk(create_line, (uint32_t)strlen(create_line));
    say_chunk(data_line, 20);
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->error, transport_error_closed);
    static char expected[4096];
    snprintf(expected, sizeof expected, "hello\n%s", create_records);
    CHECK_EQ_STR(test, text, expected);
    next_connection();
    CHECK(test, pump_until(got_head));
    snprintf(big, sizeof big, "%s%s", create_line, data_line);
    say_length(big, (uint32_t)strlen(big));
    CHECK(test, pump_until(ended));
    snprintf(expected, sizeof expected, "hello\n%sdelete 0\ncommit 1\n%s", create_records,
             "create 0 'main' ''\ncomponent 0 0 'root' 'Column'\nchildren 0 0 'children' 1\ncomponent 0 1 'title' 'Text'\n"
             "property 0 1 'text' 'Caf\xc3\xa9'\nproperty 0 1 'action' program\ncommit 2\nwrite 0 '/n' 5\ncommit 3\n");
    CHECK_EQ_STR(test, text, expected);
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, status()->sessions, 2);
    server_close(&server);
}

static bool reading_stopped(void) {
    struct pollfd watched[2];
    uint32_t count = transport_descriptors(&transport, watched, 2);
    return count == 1 && (watched[0].events & POLLIN) == 0 && transport.stream.stalled;
}

static uint32_t big_body(void) {
    uint32_t used = (uint32_t)snprintf(big, sizeof big, "%s", create_line);
    for (uint32_t i = 0; i < big_lines; i++) {
        used += (uint32_t)snprintf(big + used, sizeof big - used,
                                   "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/n\",\"value\":\"%0*u\"}}\n",
                                   big_value, i);
    }
    return used;
}

static void backpressure_loses_nothing(ctest_t *test) {
    CHECK(test, start("http", "/s", false));
    CHECK(test, pump_until(got_head));
    uint32_t length = big_body();
    char head[128];
    snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Length: %u\r\n\r\n", length);
    server_say(&server, head);
    server_queue(&server, big, length);
    draining = false;
    CHECK(test, pump_until(reading_stopped));
    uint32_t waiting = 0;
    transport_records(&transport, &waiting);
    for (uint32_t i = 0; i < 5; i++) {
        pump_once();
    }
    uint32_t still = 0;
    transport_records(&transport, &still);
    CHECK_EQ_U64(test, still, waiting);
    CHECK(test, reading_stopped());
    CHECK(test, waiting > protocol_record_reserve_bytes);
    CHECK(test, server.pending_left > 0);
    draining = true;
    CHECK(test, pump_until(ended));
    drain();
    CHECK_EQ_U64(test, record_count, 1 + 8 + 2 * big_lines);
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    server_close(&server);
}

static uint64_t inbound[512];
static uint8_t payload[512];
static RecordsProgramWriter program;

static uint32_t action_records(void) {
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program, records_op_string, (const uint8_t *)"press", 5);
    records_program_text(&program, records_op_string, (const uint8_t *)"context", 7);
    records_program_emit(&program, records_op_object, 0, 0);
    records_program_emit(&program, records_op_object, 2, 0);
    uint32_t length = records_program_finish(&program, payload, sizeof payload);
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, sizeof inbound, 1);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, 0);
    action->surface = 0;
    action->component = 1;
    action->time = 1000;
    action->payload = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    return writer.used;
}

static bool post_arrived(void) {
    uint32_t head = server_head_length(&server);
    return server.accepted >= want_accepts && head > 0 && server.used >= head + strlen(action_json);
}

static bool action_answered(void) {
    return status()->actions_sent >= 1;
}

static bool second_answered(void) {
    return status()->actions_sent >= 2;
}

static void http_action_round_trip(ctest_t *test) {
    CHECK(test, start("http", "/till.jsonl", true));
    CHECK(test, pump_until(got_head));
    say_length(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_until(ended));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    want_accepts = 2;
    CHECK(test, pump_until(post_arrived));
    char size[64];
    snprintf(size, sizeof size, "Content-Length: %u\r\n", (uint32_t)strlen(action_json));
    CHECK(test, server_has(&server, "POST /actions HTTP/1.1\r\n"));
    CHECK(test, server_has(&server, "Content-Type: application/json\r\n"));
    CHECK(test, server_has(&server, size));
    uint32_t head = server_head_length(&server);
    CHECK_EQ_MEM(test, server.request + head, server.used - head, action_json, strlen(action_json));
    say_length(data_line, (uint32_t)strlen(data_line));
    CHECK(test, pump_until(action_answered));
    CHECK(test, strstr(text, "write 0 '/n' 5\ncommit 1\n") != NULL);
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    want_accepts = 3;
    CHECK(test, pump_until(post_arrived));
    server_say(&server, "HTTP/1.1 204 No Content\r\n\r\n");
    CHECK(test, pump_until(second_answered));
    CHECK_EQ_U64(test, status()->actions_failed, 0);
    server_close(&server);
}

static bool drained(void) {
    return strstr(text, "ACT_LOST") != NULL;
}

static void a_press_on_a_page_that_is_gone_is_told_at_once(ctest_t *test) {
    static const char again[] = "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"main\"}}\n";
    CHECK(test, start("http", "/till.jsonl", true));
    CHECK(test, pump_until(got_head));
    snprintf(big, sizeof big, "%s%s%s", create_line, again, create_line);
    say_length(big, (uint32_t)strlen(big));
    CHECK(test, pump_until(ended));
    CHECK_EQ_U64(test, transport_wake_at(&transport), UINT64_MAX);
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    CHECK_EQ_U64(test, transport_wake_at(&transport), 0);
    CHECK(test, pump_until(drained));
    CHECK_EQ_U64(test, transport_wake_at(&transport), UINT64_MAX);
    CHECK_EQ_U64(test, server.accepted, 1);
    server_close(&server);
}

static uint32_t fill(uint32_t length) {
    uint32_t sent = 0;
    while (transport_send(&transport, (const uint8_t *)inbound, length) == length) {
        sent++;
    }
    return sent;
}

static bool line_arrived(void) {
    uint32_t head = server_head_length(&server);
    return server.accepted >= want_accepts && head > 0 && server.used > head && server.request[server.used - 1] == '\n';
}

static bool answer_with(const char *reply) {
    want_accepts++;
    bool arrived = pump_until(line_arrived);
    left_out += server_has(&server, "errors were left out") ? 1 : 0;
    posted += server_has(&server, "\"action\":{") ? 1 : 0;
    say_length(reply, (uint32_t)strlen(reply));
    return arrived;
}

static void goes_on_after(ctest_t *test, const char *reply, uint32_t expected) {
    CHECK(test, start("http", "/till.jsonl", true));
    CHECK(test, pump_until(got_head));
    say_length(create_line, (uint32_t)strlen(create_line));
    bool page_ended = pump_until(ended);
    CHECK(test, page_ended);
    if (!page_ended) {
        server_close(&server);
        return;
    }
    uint32_t length = action_records();
    left_out = 0;
    posted = 0;
    uint32_t sent = fill(length);
    transport_step(&transport, now);
    sent += fill(length);
    CHECK(test, sent > wrong_lines / 4);
    bool arrived = answer_with(reply);
    while (arrived && (posted < sent || left_out < expected)) {
        arrived = answer_with("");
    }
    CHECK_EQ_U64(test, posted, sent);
    CHECK_EQ_U64(test, left_out, expected);
    server_close(&server);
}

static void a_message_that_meets_a_full_outbox_does_not_stop_the_sending(ctest_t *test) {
    goes_on_after(test, data_line, 0);
}

static void errors_that_find_no_room_are_told_once(ctest_t *test) {
    for (uint32_t row = 0; row < wrong_lines; row++) {
        memcpy(big + row * 3, "{}\n", 4);
    }
    goes_on_after(test, big, 1);
}

static void websocket_action_round_trip(ctest_t *test) {
    CHECK(test, start("ws", "/stream", false));
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_frame(&server, 1, true, create_line, (uint32_t)strlen(create_line)));
    CHECK(test, pump_until(create_committed));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    CHECK(test, pump_until(pong_seen));
    CHECK_EQ_U64(test, frame.opcode, 1);
    CHECK(test, frame.masked && frame.final);
    CHECK_EQ_MEM(test, frame.payload, frame.length, action_json, strlen(action_json) - 1);
    CHECK_EQ_U64(test, status()->actions_sent, 1);
    server_close(&server);
}

static void timeout_backs_off(ctest_t *test) {
    CHECK(test, start("http", "/silent", false));
    CHECK(test, pump_until(got_head));
    CHECK_EQ_U64(test, transport_wake_at(&transport), now + open_timeout);
    CHECK_EQ_U64(test, transport_retry_delay(&transport), 0);
    uint64_t gaps[4] = {retry_first, 2 * retry_first, retry_cap, retry_cap};
    for (uint32_t i = 0; i < 4; i++) {
        now = transport.stream.started_at + open_timeout;
        pump_once();
        CHECK_EQ_U64(test, status()->failures, i + 1);
        CHECK_EQ_U64(test, status()->error, transport_error_timeout);
        CHECK_EQ_U64(test, status()->retry_at - now, gaps[i]);
        CHECK_EQ_U64(test, transport_retry_delay(&transport), gaps[i]);
        next_connection();
        CHECK(test, pump_until(got_head));
        CHECK_EQ_U64(test, transport_retry_delay(&transport), 0);
    }
    CHECK_EQ_U64(test, server.accepted, 5);
    server_close(&server);
}

static void refused_connection_waits(ctest_t *test) {
    CHECK(test, start("http", "/s", false));
    server_close(&server);
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->error, transport_error_connect);
    CHECK_EQ_U64(test, status()->state, transport_state_waiting);
    CHECK(test, hello_text());
}

static bool make_unix_dir(char *dir, char *path, uint32_t path_size) {
    if (mkdtemp(dir) == NULL) {
        return false;
    }
    int written = snprintf(path, path_size, "%s/s", dir);
    return written > 0 && (uint32_t)written <= transport_unix_path_max;
}

static bool start_unix(const char *path, bool listen_now, const char *ignored_action) {
    now = 1000000;
    text_used = 0;
    text[0] = 0;
    record_count = 0;
    draining = true;
    fresh = false;
    want_accepts = 1;
    bool listening = !listen_now || server_open_unix(&server, path);
    snprintf(stream_url, sizeof stream_url, "unix:%s", path);
    memset(&config, 0, sizeof config);
    config.stream_url = stream_url;
    config.action_url = ignored_action;
    config.retry_first_microseconds = retry_first;
    config.retry_cap_microseconds = retry_cap;
    config.open_timeout_microseconds = open_timeout;
    bool opened_now = transport_open(&transport, &config);
    drain();
    return listening && opened_now && strcmp(text, "hello\n") == 0;
}

static bool server_accepted(void) {
    return server.accepted >= want_accepts;
}

static bool unix_action_arrived(void) {
    return server.used >= strlen(action_json);
}

static bool commit_three_seen(void) {
    return strstr(text, "commit 3\n") != NULL;
}

static bool commit_one_seen(void) {
    return strstr(text, "commit 1\n") != NULL;
}

static void unix_round_trip(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, "http://127.0.0.1:9/ignored"));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK_EQ_U64(test, status()->sessions, 1);
    CHECK_EQ_U64(test, status()->http_status, 0);
    CHECK_EQ_U64(test, status()->failures, 0);
    CHECK_EQ_U64(test, status()->error, transport_error_none);
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_say(&server, data_line));
    CHECK(test, pump_until(commit_one_seen));
    CHECK_EQ_STR(test, text, expect_session());
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    CHECK(test, pump_until(unix_action_arrived));
    CHECK_EQ_MEM(test, server.request, server.used, action_json, strlen(action_json));
    CHECK_EQ_U64(test, status()->actions_sent, 1);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void unix_disconnect_starts_a_new_session(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_send(&server, data_line, 20));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->error, transport_error_closed);
    CHECK_EQ_U64(test, status()->retry_at, now + retry_first);
    static char expected[4096];
    snprintf(expected, sizeof expected, "hello\n%s", create_records);
    CHECK_EQ_STR(test, text, expected);
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_say(&server, data_line));
    CHECK(test, pump_until(commit_three_seen));
    snprintf(expected, sizeof expected, "hello\n%sdelete 0\ncommit 1\n%s", create_records,
             "create 0 'main' ''\ncomponent 0 0 'root' 'Column'\nchildren 0 0 'children' 1\ncomponent 0 1 'title' 'Text'\n"
             "property 0 1 'text' 'Caf\xc3\xa9'\nproperty 0 1 'action' program\ncommit 2\nwrite 0 '/n' 5\ncommit 3\n");
    CHECK_EQ_STR(test, text, expected);
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, status()->sessions, 2);
    CHECK_EQ_U64(test, status()->failures, 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void split_second_message_keeps_committed_records(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    snprintf(big, sizeof big, "%s%s", create_line, split_second_head);
    CHECK(test, server_say(&server, big));
    pump_once();
    CHECK(test, server_say(&server, split_second_tail));
    CHECK(test, pump_until(commit_three_seen));
    static char expected[4096];
    snprintf(expected, sizeof expected,
             "hello\n%sdelete 0\ncommit 1\n"
             "create 0 'main' ''\ncomponent 0 0 'root' 'Column'\nchildren 0 0 'children' 1\n"
             "component 0 1 'title' 'Text'\nproperty 0 1 'text' 'Caf\xc3\xa9'\n"
             "property 0 1 'action' program\ncommit 2\n"
             "component 0 0 'root' 'Column'\nchildren 0 0 'children' 1\n"
             "component 0 1 'title' 'Text'\nproperty 0 1 'text' 'Split session'\ncommit 3\n",
             create_records);
    CHECK_EQ_STR(test, text, expected);
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, transport.protocol.refused, 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void unix_refused_and_backs_off(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, false, NULL));
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->error, transport_error_connect);
    CHECK_EQ_U64(test, status()->state, transport_state_waiting);
    CHECK_EQ_U64(test, status()->retry_at, now + retry_first);
    CHECK_EQ_U64(test, transport_wake_at(&transport), now + retry_first);
    now = status()->retry_at;
    CHECK(test, pump_until(failed_twice));
    CHECK_EQ_U64(test, status()->error, transport_error_connect);
    CHECK_EQ_U64(test, status()->retry_at, now + 2 * retry_first);
    transport_close(&transport);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void refused_first_connect_sends_hello_once(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, false, NULL));
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->state, transport_state_waiting);
    CHECK_EQ_U64(test, status()->error, transport_error_connect);
    CHECK_EQ_STR(test, text, "hello\n");
    CHECK(test, server_open_unix(&server, path));
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, !transport_delete_held(&transport));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    static char expected[4096];
    snprintf(expected, sizeof expected, "hello\n%s", create_records);
    CHECK_EQ_STR(test, text, expected);
    CHECK_EQ_U64(test, transport.protocol.refused, 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void check_waiting_empty_socket(ctest_t *test) {
    CHECK(test, pump_until(waiting_again));
    CHECK_EQ_U64(test, status()->error, transport_error_closed);
    CHECK_EQ_U64(test, status()->failures, 2);
    CHECK(test, status()->retry_at > now);
    CHECK_EQ_U64(test, transport_wake_at(&transport), status()->retry_at);
    struct pollfd watched[2];
    CHECK_EQ_U64(test, transport_descriptors(&transport, watched, 2), 0);
}

static void check_replaced_session(ctest_t *test) {
    static char expected[4096];
    snprintf(expected, sizeof expected, "hello\n%sdelete 0\ncommit 1\n%s", create_records,
             "create 0 'main' ''\ncomponent 0 0 'root' 'Column'\nchildren 0 0 'children' 1\ncomponent 0 1 'title' 'Text'\n"
             "property 0 1 'text' 'Caf\xc3\xa9'\nproperty 0 1 'action' program\ncommit 2\nwrite 0 '/n' 5\ncommit 3\n");
    CHECK_EQ_STR(test, text, expected);
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, status()->sessions, 3);
    CHECK_EQ_U64(test, status()->failures, 0);
}

static void unix_empty_reconnect_retries(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    server_hang_up(&server);
    check_waiting_empty_socket(test);
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_say(&server, data_line));
    CHECK(test, pump_until(commit_three_seen));
    check_replaced_session(test);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void http_empty_reconnect_with_head(ctest_t *test, const char *head) {
    CHECK(test, start("http", "/s", false));
    CHECK(test, pump_until(got_head));
    server_say(&server, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n");
    say_chunk(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    next_connection();
    CHECK(test, pump_until(got_head));
    server_say(&server, head);
    CHECK(test, pump_until(opened));
    server_hang_up(&server);
    check_waiting_empty_socket(test);
    next_connection();
    CHECK(test, pump_until(got_head));
    snprintf(big, sizeof big, "%s%s", create_line, data_line);
    say_length(big, (uint32_t)strlen(big));
    CHECK(test, pump_until(ended));
    check_replaced_session(test);
    server_close(&server);
}

static void http_empty_reconnect_retries(ctest_t *test) {
    http_empty_reconnect_with_head(test, "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n");
}

static void http_chunk_empty_reconnect_retries(ctest_t *test) {
    http_empty_reconnect_with_head(test, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\n");
}

static void websocket_empty_reconnect_retries(ctest_t *test) {
    CHECK(test, start("ws", "/stream", false));
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_frame(&server, 1, true, create_line, (uint32_t)strlen(create_line) - 1));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    next_connection();
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_send(&server, "\x81\x05", 2));
    pump_once();
    server_hang_up(&server);
    check_waiting_empty_socket(test);
    next_connection();
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_frame(&server, 1, true, create_line, (uint32_t)strlen(create_line) - 1));
    CHECK(test, server_frame(&server, 1, true, data_line, (uint32_t)strlen(data_line) - 1));
    CHECK(test, pump_until(commit_three_seen));
    check_replaced_session(test);
    server_close(&server);
}

static void unix_empty_reconnects_back_off_to_cap(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->retry_at - now, retry_first);
    uint64_t gaps[4] = {2 * retry_first, retry_cap, retry_cap, retry_cap};
    for (uint32_t i = 0; i < 4; i++) {
        next_connection();
        CHECK(test, pump_until(server_accepted));
        CHECK(test, pump_until(opened));
        server_hang_up(&server);
        CHECK(test, pump_until(waiting_again));
        CHECK_EQ_U64(test, status()->error, transport_error_closed);
        CHECK_EQ_U64(test, status()->failures, i + 2);
        CHECK_EQ_U64(test, status()->retry_at - now, gaps[i]);
        CHECK_EQ_U64(test, transport_wake_at(&transport), status()->retry_at);
        struct pollfd watched[2];
        CHECK_EQ_U64(test, transport_descriptors(&transport, watched, 2), 0);
    }
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_say(&server, data_line));
    CHECK(test, pump_until(commit_three_seen));
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, status()->sessions, 6);
    CHECK_EQ_U64(test, status()->failures, 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void unix_reconnect_bytes_with_eof_loses_nothing(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_say(&server, data_line));
    server_hang_up(&server);
    CHECK(test, pump_until(commit_three_seen));
    static char expected[4096];
    snprintf(expected, sizeof expected, "hello\n%sdelete 0\ncommit 1\n%s", create_records,
             "create 0 'main' ''\ncomponent 0 0 'root' 'Column'\nchildren 0 0 'children' 1\ncomponent 0 1 'title' 'Text'\n"
             "property 0 1 'text' 'Caf\xc3\xa9'\nproperty 0 1 'action' program\ncommit 2\nwrite 0 '/n' 5\ncommit 3\n");
    CHECK_EQ_STR(test, text, expected);
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK(test, waiting_again());
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void unix_eof_while_stalled_loses_nothing(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    uint32_t length = (uint32_t)strlen(data_line);
    memcpy(transport.stream.input, data_line, length);
    transport.stream.in_start = 0;
    transport.stream.in_used = length;
    transport.stream.eof = true;
    uint32_t previous_owner = transport.owner;
    transport.owner = transport.action.role;
    transport_step(&transport, now);
    CHECK_EQ_U64(test, status()->state, transport_state_open);
    CHECK(test, transport.stream.stalled);
    CHECK_EQ_U64(test, transport.stream.in_used - transport.stream.in_start, length);
    transport.owner = previous_owner;
    CHECK(test, pump_until(commit_one_seen));
    CHECK_EQ_STR(test, text, expect_session());
    CHECK_EQ_U64(test, status()->state, transport_state_waiting);
    CHECK_EQ_U64(test, status()->error, transport_error_closed);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void stalled_stream_waits_while_action_owns_protocol(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(server_accepted));
    CHECK_EQ_U64(test, transport.pending_delete.state, transport_delete_state_none);
    CHECK(test, !transport.reset_pending);
    uint32_t length = (uint32_t)strlen(data_line);
    memcpy(transport.stream.input, data_line, length);
    transport.stream.in_start = 0;
    transport.stream.in_used = length;
    transport.owner = transport.action.role;
    transport_step(&transport, now);
    CHECK(test, transport.stream.stalled);
    CHECK(test, transport.stream.in_used > transport.stream.in_start);
    CHECK(test, transport_wake_at(&transport) != 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void check_empty_first_failure(ctest_t *test, uint32_t expected_failures, uint64_t expected_gap) {
    CHECK(test, pump_until(waiting_again));
    CHECK_EQ_U64(test, status()->error, transport_error_closed);
    CHECK_EQ_U64(test, status()->failures, expected_failures);
    CHECK_EQ_U64(test, status()->retry_at - now, expected_gap);
    CHECK_EQ_U64(test, transport_wake_at(&transport), status()->retry_at);
    struct pollfd watched[2];
    CHECK_EQ_U64(test, transport_descriptors(&transport, watched, 2), 0);
}

static void unix_empty_first_connects_back_off_to_cap(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    uint64_t gaps[5] = {retry_first, 2 * retry_first, retry_cap, retry_cap, retry_cap};
    for (uint32_t i = 0; i < 5; i++) {
        if (i > 0) {
            next_connection();
        }
        CHECK(test, pump_until(server_accepted));
        CHECK(test, pump_until(opened));
        server_hang_up(&server);
        check_empty_first_failure(test, i + 1, gaps[i]);
    }
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_say(&server, data_line));
    CHECK(test, pump_until(commit_one_seen));
    CHECK_EQ_STR(test, text, expect_session());
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, status()->sessions, 6);
    CHECK_EQ_U64(test, status()->failures, 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void http_empty_first_connects_back_off_to_cap(ctest_t *test) {
    CHECK(test, start("http", "/s", false));
    uint64_t gaps[5] = {retry_first, 2 * retry_first, retry_cap, retry_cap, retry_cap};
    for (uint32_t i = 0; i < 5; i++) {
        if (i > 0) {
            next_connection();
        }
        CHECK(test, pump_until(got_head));
        server_say(&server, "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n");
        CHECK(test, pump_until(opened));
        server_hang_up(&server);
        check_empty_first_failure(test, i + 1, gaps[i]);
    }
    next_connection();
    CHECK(test, pump_until(got_head));
    snprintf(big, sizeof big, "%s%s", create_line, data_line);
    say_length(big, (uint32_t)strlen(big));
    CHECK(test, pump_until(ended));
    CHECK_EQ_STR(test, text, expect_session());
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, status()->sessions, 6);
    CHECK_EQ_U64(test, status()->failures, 0);
    server_close(&server);
}

static void websocket_empty_first_connects_back_off_to_cap(ctest_t *test) {
    CHECK(test, start("ws", "/stream", false));
    uint64_t gaps[5] = {retry_first, 2 * retry_first, retry_cap, retry_cap, retry_cap};
    for (uint32_t i = 0; i < 5; i++) {
        if (i > 0) {
            next_connection();
        }
        CHECK(test, pump_until(got_head));
        CHECK(test, server_handshake(&server));
        CHECK(test, pump_until(opened));
        server_hang_up(&server);
        check_empty_first_failure(test, i + 1, gaps[i]);
    }
    next_connection();
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_frame(&server, 1, true, create_line, (uint32_t)strlen(create_line) - 1));
    CHECK(test, server_frame(&server, 1, true, data_line, (uint32_t)strlen(data_line) - 1));
    CHECK(test, pump_until(commit_one_seen));
    CHECK_EQ_STR(test, text, expect_session());
    CHECK_EQ_U64(test, transport.protocol.errors, 0);
    CHECK_EQ_U64(test, status()->sessions, 6);
    CHECK_EQ_U64(test, status()->failures, 0);
    server_close(&server);
}

static void first_bytes_reset_failures_without_reset_pending(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, !transport.reset_pending);
    CHECK_EQ_U64(test, status()->failures, 1);
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    CHECK_EQ_U64(test, status()->failures, 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void first_bytes_reset_failures_with_reset_pending(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, transport.reset_pending);
    CHECK_EQ_U64(test, status()->failures, 1);
    CHECK(test, server_say(&server, create_line));
    CHECK(test, server_say(&server, data_line));
    CHECK(test, pump_until(commit_three_seen));
    CHECK(test, !transport.reset_pending);
    CHECK_EQ_U64(test, status()->failures, 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void quiet_stream_without_bytes_keeps_backoff(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->retry_at - now, retry_first);
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    now += 10 * retry_cap;
    pump_once();
    CHECK(test, opened());
    CHECK_EQ_U64(test, status()->failures, 1);
    server_hang_up(&server);
    check_empty_first_failure(test, 2, 2 * retry_first);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void quiet_stream_with_bytes_retries_at_first_delay(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->retry_at - now, retry_first);
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    CHECK_EQ_U64(test, status()->failures, 0);
    now += 10 * retry_cap;
    pump_once();
    CHECK(test, opened());
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    CHECK_EQ_U64(test, status()->failures, 1);
    CHECK_EQ_U64(test, status()->retry_at - now, retry_first);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static uint32_t count_text(const char *needle) {
    uint32_t count = 0;
    size_t length = strlen(needle);
    const char *found = strstr(text, needle);
    while (found != NULL) {
        count++;
        found = strstr(found + length, needle);
    }
    return count;
}

static bool lost_once(void) {
    return count_text("ACT_LOST") >= 1;
}

static bool action_failed_once(void) {
    return status()->actions_failed >= 1;
}

static bool half_message_open(void) {
    return !protocol_idle(&transport.protocol);
}

static bool action_server_post(void) {
    uint32_t head = server_head_length(&action_server);
    return action_server.accepted >= 1 && head > 0 && action_server.used >= head + strlen(action_json);
}

static bool start_dual(void) {
    now = 1000000;
    text_used = 0;
    text[0] = 0;
    record_count = 0;
    draining = true;
    fresh = false;
    want_accepts = 1;
    bool listening = server_open(&server) && server_open(&action_server);
    snprintf(stream_url, sizeof stream_url, "http://127.0.0.1:%u/stream", server.port);
    snprintf(action_url, sizeof action_url, "http://127.0.0.1:%u/actions", action_server.port);
    memset(&config, 0, sizeof config);
    config.stream_url = stream_url;
    config.action_url = action_url;
    config.retry_first_microseconds = retry_first;
    config.retry_cap_microseconds = retry_cap;
    config.open_timeout_microseconds = open_timeout;
    bool opened_now = transport_open(&transport, &config);
    drain();
    return listening && opened_now && strcmp(text, "hello\n") == 0;
}

static void pump_dual_once(void) {
    struct pollfd watched[6];
    uint32_t count = transport_descriptors(&transport, watched, 2);
    watched[count] = (struct pollfd){server.listener, POLLIN, 0};
    watched[count + 1] = (struct pollfd){server.peer, server.pending_left > 0 ? POLLIN | POLLOUT : POLLIN, 0};
    watched[count + 2] = (struct pollfd){action_server.listener, POLLIN, 0};
    watched[count + 3] = (struct pollfd){action_server.peer, POLLIN, 0};
    int ready = poll(watched, count + 4, fresh ? 0 : pump_poll_milliseconds);
    PumpProgress before = pump_progress();
    transport_step(&transport, now);
    server_poll(&server);
    server_poll(&action_server);
    fresh = draining && drain();
    if (fresh) {
        transport_step(&transport, now);
    }
    PumpProgress after = pump_progress();
    if (ready != 0 && !fresh && same_progress(&before, &after)) {
        pump_sleep();
    }
}

static bool pump_dual_until(bool (*done)(void)) {
    uint64_t begun = 0;
    if (!monotonic_milliseconds(&begun)) {
        return done();
    }
    for (;;) {
        if (done()) {
            return true;
        }
        uint64_t current = 0;
        if (!monotonic_milliseconds(&current) || current - begun >= pump_deadline_milliseconds) {
            return done();
        }
        pump_dual_once();
    }
}

static void ws_action_after_clean_end_is_told_lost(ctest_t *test) {
    static const uint8_t close_ok[2] = {0x03, 0xe8};
    CHECK(test, start("ws", "/stream", false));
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_frame(&server, 1, true, create_line, (uint32_t)strlen(create_line)));
    CHECK(test, pump_until(create_committed));
    CHECK(test, server_frame(&server, 8, true, close_ok, sizeof close_ok));
    CHECK(test, pump_until(ended));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    CHECK(test, pump_until(lost_once));
    CHECK_EQ_U64(test, status()->lines_dropped, 1);
    CHECK_EQ_U64(test, status()->actions_sent, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 1);
    CHECK_EQ_U64(test, status()->state, transport_state_ended);
    server_close(&server);
}

static void ws_waiting_line_dropped_is_told_lost(ctest_t *test) {
    CHECK(test, start("ws", "/stream", false));
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_frame(&server, 1, true, create_line, (uint32_t)strlen(create_line)));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    CHECK_EQ_U64(test, status()->lines_dropped, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 0);
    server_close(&server);
    next_connection();
    CHECK(test, pump_until(failed_twice));
    CHECK(test, pump_until(lost_once));
    CHECK_EQ_U64(test, status()->lines_dropped, 1);
    CHECK_EQ_U64(test, status()->actions_sent, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 1);
}

static void ws_waiting_line_sent_on_reconnect_not_told_lost(ctest_t *test) {
    CHECK(test, start("ws", "/stream", false));
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, server_frame(&server, 1, true, create_line, (uint32_t)strlen(create_line)));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    next_connection();
    CHECK(test, pump_until(got_head));
    CHECK(test, server_handshake(&server));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(pong_seen));
    CHECK_EQ_U64(test, status()->actions_sent, 1);
    CHECK_EQ_U64(test, status()->lines_dropped, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 0);
    server_close(&server);
}

static void unix_waiting_line_sent_on_reconnect_not_told_lost(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    next_connection();
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, pump_until(unix_action_arrived));
    CHECK_EQ_U64(test, status()->actions_sent, 1);
    CHECK_EQ_U64(test, status()->lines_dropped, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 0);
    transport_close(&transport);
    server_close(&server);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void unix_waiting_line_dropped_is_told_lost(ctest_t *test) {
    char dir[] = "/tmp/jui-u-XXXXXX";
    char path[108];
    CHECK(test, make_unix_dir(dir, path, sizeof path));
    CHECK(test, start_unix(path, true, NULL));
    CHECK(test, pump_until(server_accepted));
    CHECK(test, pump_until(opened));
    CHECK(test, server_say(&server, create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    server_close(&server);
    next_connection();
    CHECK(test, pump_until(failed_twice));
    CHECK(test, pump_until(lost_once));
    CHECK_EQ_U64(test, status()->lines_dropped, 1);
    CHECK_EQ_U64(test, status()->actions_sent, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 1);
    transport_close(&transport);
    CHECK_EQ_U64(test, (uint64_t)(rmdir(dir) == 0 ? 1 : 0), 1);
}

static void action_failed_during_half_message_waits_for_end(ctest_t *test) {
    static const char chunk_head[] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    static const char half_a[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/n\",";
    static const char half_b[] = "\"value\":5}}\n";
    CHECK(test, start_dual());
    CHECK(test, pump_dual_until(got_head));
    CHECK(test, server_say(&server, chunk_head));
    say_chunk(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_dual_until(create_committed));
    say_chunk(half_a, (uint32_t)strlen(half_a));
    CHECK(test, pump_dual_until(half_message_open));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    CHECK(test, pump_dual_until(action_server_post));
    server_hang_up(&action_server);
    CHECK(test, pump_dual_until(action_failed_once));
    CHECK(test, transport.act_lost);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 0);
    say_chunk(half_b, (uint32_t)strlen(half_b));
    CHECK(test, pump_dual_until(lost_once));
    const char *data = strstr(text, data_records);
    const char *lost = strstr(text, "ACT_LOST");
    CHECK(test, data != NULL && lost != NULL && data < lost);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 1);
    CHECK(test, !transport.act_lost);
    server_close(&action_server);
    server_close(&server);
}

static void status_500_post_is_told_lost(ctest_t *test) {
    CHECK(test, start("http", "/till.jsonl", true));
    CHECK(test, pump_until(got_head));
    say_length(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_until(ended));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    want_accepts = 2;
    CHECK(test, pump_until(post_arrived));
    CHECK(test, server_say(&server, "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\n\r\n"));
    CHECK(test, pump_until(lost_once));
    CHECK_EQ_U64(test, status()->actions_failed, 1);
    CHECK_EQ_U64(test, status()->actions_sent, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 1);
    server_close(&server);
}

static void timed_out_post_is_told_lost(ctest_t *test) {
    CHECK(test, start("http", "/till.jsonl", true));
    CHECK(test, pump_until(got_head));
    say_length(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_until(ended));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    want_accepts = 2;
    CHECK(test, pump_until(post_arrived));
    now = transport.action.started_at + open_timeout;
    pump_once();
    CHECK(test, pump_until(lost_once));
    CHECK_EQ_U64(test, status()->actions_failed, 1);
    CHECK_EQ_U64(test, status()->actions_sent, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 1);
    server_close(&server);
}

static void agent_gone_counts_down_and_does_not_repeat_word(ctest_t *test) {
    static const char chunk_head[] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    CHECK(test, start_dual());
    CHECK(test, pump_dual_until(got_head));
    CHECK(test, server_say(&server, chunk_head));
    say_chunk(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_dual_until(create_committed));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    CHECK(test, pump_dual_until(action_server_post));
    server_hang_up(&action_server);
    server_hang_up(&server);
    CHECK(test, pump_dual_until(failed_once));
    CHECK(test, pump_dual_until(lost_once));
    CHECK_EQ_U64(test, status()->state, transport_state_waiting);
    CHECK_EQ_U64(test, status()->actions_failed, 1);
    CHECK_EQ_U64(test, status()->retry_at - now, retry_first);
    CHECK_EQ_U64(test, transport_retry_delay(&transport), retry_first);
    CHECK_EQ_U64(test, transport_wake_at(&transport), status()->retry_at);
    CHECK(test, !transport.act_lost);
    next_connection();
    CHECK(test, pump_dual_until(got_head));
    CHECK(test, server_say(&server, chunk_head));
    say_chunk(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_dual_until(commit_one_seen));
    CHECK_EQ_U64(test, status()->sessions, 2);
    CHECK_EQ_U64(test, status()->failures, 0);
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 1);
    server_close(&action_server);
    server_close(&server);
}

static void http_without_action_url_never_tells_lost_on_drop(ctest_t *test) {
    static const char chunk_head[] = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n";
    CHECK(test, start("http", "/till.jsonl", false));
    CHECK(test, pump_until(got_head));
    CHECK(test, server_say(&server, chunk_head));
    say_chunk(create_line, (uint32_t)strlen(create_line));
    CHECK(test, pump_until(create_committed));
    server_hang_up(&server);
    CHECK(test, pump_until(failed_once));
    uint32_t length = action_records();
    CHECK_EQ_U64(test, transport_send(&transport, (const uint8_t *)inbound, length), length);
    server_close(&server);
    next_connection();
    CHECK(test, pump_until(failed_twice));
    CHECK_EQ_U64(test, count_text("ACT_LOST"), 0);
    CHECK(test, !transport.act_lost);
}

CTEST_SUITE("transport",
            {"accept_matches_the_rfc", accept_matches_the_rfc},
            {"urls_parse_or_refuse", urls_parse_or_refuse},
            {"http_content_length", http_content_length},
            {"http_chunked_edges", http_chunked_edges},
            {"http_close_delimited", http_close_delimited},
            {"http_failure_retries", http_failure_retries},
            {"websocket_frames", websocket_frames},
            {"websocket_refuses_bad_frames", websocket_refuses_bad_frames},
            {"disconnect_starts_a_new_session", disconnect_starts_a_new_session},
            {"backpressure_loses_nothing", backpressure_loses_nothing},
            {"http_action_round_trip", http_action_round_trip},
            {"a_press_on_a_page_that_is_gone_is_told_at_once", a_press_on_a_page_that_is_gone_is_told_at_once},
            {"a_message_that_meets_a_full_outbox_does_not_stop_the_sending", a_message_that_meets_a_full_outbox_does_not_stop_the_sending},
            {"errors_that_find_no_room_are_told_once", errors_that_find_no_room_are_told_once},
            {"websocket_action_round_trip", websocket_action_round_trip},
            {"timeout_backs_off", timeout_backs_off},
            {"refused_connection_waits", refused_connection_waits},
            {"unix_round_trip", unix_round_trip},
            {"unix_disconnect_starts_a_new_session", unix_disconnect_starts_a_new_session},
            {"split_second_message_keeps_committed_records", split_second_message_keeps_committed_records},
            {"refused_first_connect_sends_hello_once", refused_first_connect_sends_hello_once},
            {"stalled_stream_waits_while_action_owns_protocol", stalled_stream_waits_while_action_owns_protocol},
            {"unix_empty_reconnect_retries", unix_empty_reconnect_retries},
            {"http_empty_reconnect_retries", http_empty_reconnect_retries},
            {"http_chunk_empty_reconnect_retries", http_chunk_empty_reconnect_retries},
            {"websocket_empty_reconnect_retries", websocket_empty_reconnect_retries},
            {"unix_empty_reconnects_back_off_to_cap", unix_empty_reconnects_back_off_to_cap},
            {"unix_reconnect_bytes_with_eof_loses_nothing", unix_reconnect_bytes_with_eof_loses_nothing},
            {"unix_eof_while_stalled_loses_nothing", unix_eof_while_stalled_loses_nothing},
            {"unix_empty_first_connects_back_off_to_cap", unix_empty_first_connects_back_off_to_cap},
            {"http_empty_first_connects_back_off_to_cap", http_empty_first_connects_back_off_to_cap},
            {"websocket_empty_first_connects_back_off_to_cap", websocket_empty_first_connects_back_off_to_cap},
            {"first_bytes_reset_failures_without_reset_pending", first_bytes_reset_failures_without_reset_pending},
            {"first_bytes_reset_failures_with_reset_pending", first_bytes_reset_failures_with_reset_pending},
            {"quiet_stream_without_bytes_keeps_backoff", quiet_stream_without_bytes_keeps_backoff},
            {"quiet_stream_with_bytes_retries_at_first_delay", quiet_stream_with_bytes_retries_at_first_delay},
            {"ws_action_after_clean_end_is_told_lost", ws_action_after_clean_end_is_told_lost},
            {"ws_waiting_line_dropped_is_told_lost", ws_waiting_line_dropped_is_told_lost},
            {"ws_waiting_line_sent_on_reconnect_not_told_lost", ws_waiting_line_sent_on_reconnect_not_told_lost},
            {"unix_waiting_line_sent_on_reconnect_not_told_lost", unix_waiting_line_sent_on_reconnect_not_told_lost},
            {"unix_waiting_line_dropped_is_told_lost", unix_waiting_line_dropped_is_told_lost},
            {"action_failed_during_half_message_waits_for_end", action_failed_during_half_message_waits_for_end},
            {"status_500_post_is_told_lost", status_500_post_is_told_lost},
            {"timed_out_post_is_told_lost", timed_out_post_is_told_lost},
            {"agent_gone_counts_down_and_does_not_repeat_word", agent_gone_counts_down_and_does_not_repeat_word},
            {"http_without_action_url_never_tells_lost_on_drop", http_without_action_url_never_tells_lost_on_drop},
            {"unix_refused_and_backs_off", unix_refused_and_backs_off})
