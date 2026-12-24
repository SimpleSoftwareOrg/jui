#define _GNU_SOURCE 1

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "core/components/basic/basic.h"
#include "core/engine/engine.h"
#include "ctest/ctest.h"
#include "platform/android/agent/agent.h"

enum { served_cap = 2, request_cap = 8192, reply_cap = 4096, viewport_side = 480, unit_scale = 1024, tap_spot = 640, step_limit = 64,
       wake_micros = 50000, wrong_lines = 1000, rounds_each = 4 };

static const char button_surface[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"g\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"g\",\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
    "\"action\":{\"event\":{\"name\":\"button\",\"context\":{\"variant\":\"primary\"}}}},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go\"}]}}\n";
static const char expected_post[] = "POST /g/actions";
static const char value_line[] = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"g\",\"path\":\"/n\",\"value\":5}}\n";
static const char expected_action[] = "\"action\":{\"name\":\"button\"";

static const char *const basic_names[jui_basic_kind_count] = {
    [jui_basic_text] = "Text",       [jui_basic_row] = "Row",         [jui_basic_column] = "Column",       [jui_basic_list] = "List",
    [jui_basic_card] = "Card",       [jui_basic_divider] = "Divider", [jui_basic_button] = "Button",       [jui_basic_text_field] = "TextField",
    [jui_basic_check_box] = "CheckBox", [jui_basic_icon] = "Icon",     [jui_basic_image] = "Image",     [jui_basic_slider] = "Slider",
    [jui_basic_date_time] = "DateTimeInput",
};
static const PackagesEntry app_entries[] = {{jui_basic_catalog_id, NULL, basic_names, jui_basic_kind_count, NULL}};
static const PackagesList app_list = {app_entries, 1};
static const PackagesList empty_list = {NULL, 0};

struct server_state {
    int listener;
    uint16_t port;
    uint32_t count;
    const char *bodies[served_cap];
    char requests[served_cap][request_cap];
    char request[request_cap];
    uint32_t actions;
    uint32_t left_out;
    char reply[reply_cap];
    char address[agent_name_bytes];
    pthread_t thread;
};

static struct server_state server;
static JuiEngine engine;
static _Alignas(8) uint8_t scratch[request_cap];

static bool request_done(const char *request, size_t length) {
    const char *end = strstr(request, "\r\n\r\n");
    const char *sized = strstr(request, "Content-Length: ");
    size_t body = 0;
    if (end == NULL) {
        return false;
    }
    if (sized != NULL && sized < end) {
        body = (size_t)strtoul(sized + strlen("Content-Length: "), NULL, 10);
    }
    return length >= (size_t)(end - request) + 4u + body;
}

static void read_request(int client, char *request) {
    size_t length = 0;
    ssize_t count = 1;
    while (count > 0 && length < request_cap - 1u && !request_done(request, length)) {
        count = recv(client, request + length, request_cap - 1u - length, 0);
        length += count > 0 ? (size_t)count : 0u;
        request[length] = 0;
    }
}

static void answer(int client, const char *body) {
    int length = snprintf(server.reply, sizeof server.reply, "HTTP/1.1 200 OK\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
                          strlen(body), body);
    if (length > 0 && send(client, server.reply, (size_t)length, 0) < 0) {
        server.reply[0] = 0;
    }
}

static void *serve(void *unused) {
    (void)unused;
    for (uint32_t index = 0; index < server.count; index++) {
        int client = accept(server.listener, NULL, NULL);
        if (client < 0) {
            return NULL;
        }
        char *request = index < served_cap ? server.requests[index] : server.request;
        read_request(client, request);
        server.actions += strstr(request, expected_action) != NULL ? 1u : 0u;
        server.left_out += strstr(request, "errors were left out") != NULL ? 1u : 0u;
        answer(client, index < served_cap ? server.bodies[index] : "");
        (void)close(client);
    }
    return NULL;
}

static bool start_server(const char *first, const char *second, uint32_t count) {
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = 0, .sin_addr = {htonl(INADDR_LOOPBACK)}};
    socklen_t size = sizeof address;
    server = (struct server_state){.count = count, .bodies = {first, second}};
    server.listener = socket(AF_INET, SOCK_STREAM, 0);
    const void *place = &address;
    bool bound = server.listener >= 0 && bind(server.listener, place, sizeof address) == 0 && listen(server.listener, served_cap) == 0;
    bool named = bound && getsockname(server.listener, (void *)&address, &size) == 0;
    (void)snprintf(server.address, sizeof server.address, "127.0.0.1:%u", (unsigned)ntohs(address.sin_port));
    return named && pthread_create(&server.thread, NULL, serve, NULL) == 0;
}

static bool stop_server(void) {
    bool joined = pthread_join(server.thread, NULL) == 0;
    return close(server.listener) == 0 && joined;
}

static void fetch_reads_the_reply_body(ctest_t *test) {
    CHECK(test, start_server("hello", NULL, 1));
    CHECK(test, agent_open(&empty_list, NULL, server.address));
    CHECK_EQ_U64(test, agent_step(), agent_quiet);
    AgentBody body;
    CHECK(test, agent_fetch("/fonts/a.ttf", &body));
    CHECK(test, body.length == 5 && memcmp(body.bytes, "hello", 5) == 0);
    CHECK(test, stop_server());
    CHECK(test, strncmp(server.requests[0], "GET /fonts/a.ttf HTTP/1.1", strlen("GET /fonts/a.ttf HTTP/1.1")) == 0);
    CHECK_EQ_U64(test, agent_report().fetches, 1);
}

static void unusable_servers_fail_with_a_reason(ctest_t *test) {
    AgentBody body;
    CHECK(test, agent_open(&empty_list, NULL, "nowhere"));
    CHECK(test, !agent_fetch("/x", &body));
    CHECK_EQ_U64(test, agent_report().failure, agent_failure_address);
    CHECK(test, !agent_open(&empty_list, "a_screen_name_far_too_long_for_the_agent_to_keep_it_in_its_fixed_buffer_of_ninety_two_bytes_x", "1.2.3.4:5"));
}

static uint32_t apply_records(void) {
    uint32_t length = 0;
    uint32_t refused = 0;
    const uint8_t *bytes = agent_records_open(&length);
    for (uint32_t offset = 0; offset < length;) {
        uint32_t size = records_check(bytes + offset, length - offset);
        JuiBytes record = {bytes + offset, size};
        refused += size == 0 || jui_engine_apply(&engine, record) != jui_apply_ok ? 1 : 0;
        offset += size > 0 ? size : length;
    }
    agent_records_close(length);
    return length > 0 && refused == 0 ? length : 0;
}

static bool put(uint32_t kind, void *record, uint32_t size) {
    RecordsWriter writer;
    records_writer_open(&writer, scratch, sizeof scratch, 0);
    void *slot = records_writer_start(&writer, kind, RECORDS_NONE);
    if (slot == NULL) {
        return false;
    }
    memcpy((uint8_t *)slot + records_header_bytes, (uint8_t *)record + records_header_bytes, size - records_header_bytes);
    uint32_t length = records_writer_finish(&writer);
    JuiBytes bytes = {scratch, length};
    return length > 0 && jui_engine_apply(&engine, bytes) == jui_apply_ok;
}

static bool tap(void) {
    RecordsViewport viewport = {{0, 0, 0, 0}, 0, viewport_side, viewport_side, unit_scale, 0};
    RecordsPointer pointer = {{0, 0, 0, 0}, 0, records_pointer_down, 0, tap_spot, tap_spot, 0, 0, 1, 0};
    bool shown = put(records_kind_viewport, &viewport, sizeof viewport);
    jui_engine_frame(&engine);
    bool down = put(records_kind_pointer, &pointer, sizeof pointer);
    pointer.phase = records_pointer_up;
    pointer.buttons = 0;
    bool released = put(records_kind_pointer, &pointer, sizeof pointer);
    jui_engine_frame(&engine);
    return shown && down && released;
}

static uint32_t step_until(uint32_t wanted) {
    uint32_t happened = 0;
    for (uint32_t round = 0; round < step_limit && (happened & wanted) == 0; round++) {
        happened |= agent_step();
    }
    return happened;
}

static void session_records_and_actions_round_trip(ctest_t *test) {
    CHECK(test, start_server(button_surface, "", 2));
    CHECK(test, agent_open(&app_list, "g", server.address));
    jui_engine_init(&engine);
    CHECK(test, (step_until(agent_session_started) & agent_session_started) != 0);
    CHECK(test, (step_until(agent_fed) & agent_fed) != 0);
    CHECK_EQ_U64(test, agent_step(), agent_quiet);
    CHECK_EQ_U64(test, agent_next_at(), UINT64_MAX);
    CHECK(test, apply_records() > 0);
    agent_wait(UINT64_MAX);
    CHECK(test, tap());
    JuiBytes outbox = jui_engine_outbox(&engine);
    CHECK(test, outbox.length > 0);
    CHECK_EQ_U64(test, agent_send(outbox.bytes, outbox.length), outbox.length);
    agent_wait(UINT64_MAX);
    CHECK(test, (step_until(agent_posted) & agent_posted) != 0);
    CHECK(test, stop_server());
    CHECK(test, strncmp(server.requests[0], "GET /g.jsonl", strlen("GET /g.jsonl")) == 0);
    CHECK(test, strncmp(server.requests[1], expected_post, strlen(expected_post)) == 0);
    CHECK(test, strstr(server.requests[1], expected_action) != NULL);
    CHECK_EQ_U64(test, agent_report().refused, 0);
}

static uint32_t fill(void) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    uint32_t sent = 0;
    while (outbox.length > 0 && agent_send(outbox.bytes, outbox.length) == outbox.length) {
        sent++;
    }
    return sent;
}

static void goes_on_after(ctest_t *test, const char *reply, uint32_t left_out) {
    CHECK(test, start_server(button_surface, reply, UINT32_MAX));
    CHECK(test, agent_open(&app_list, "g", server.address));
    jui_engine_init(&engine);
    CHECK(test, (step_until(agent_fed) & agent_fed) != 0);
    CHECK(test, apply_records() > 0);
    CHECK(test, tap());
    uint32_t sent = fill();
    CHECK(test, (step_until(agent_posted) & agent_posted) != 0);
    sent += fill();
    CHECK(test, sent > wrong_lines / rounds_each);
    for (uint32_t round = 0; round < sent * rounds_each; round++) {
        (void)agent_step();
        (void)apply_records();
    }
    CHECK_EQ_U64(test, agent_report().refused, 0);
    (void)shutdown(server.listener, SHUT_RDWR);
    CHECK(test, stop_server());
    CHECK_EQ_U64(test, server.actions, sent);
    CHECK_EQ_U64(test, server.left_out, left_out);
}

static void a_message_that_meets_a_full_outbox_does_not_stop_the_sending(ctest_t *test) {
    goes_on_after(test, value_line, 0);
}

static void errors_that_find_no_room_are_told_once(ctest_t *test) {
    static char wrong[reply_cap];
    for (uint32_t line = 0; line < wrong_lines; line++) {
        memcpy(wrong + line * 3u, "{}\n", 4);
    }
    goes_on_after(test, wrong, 1);
}

static void a_failed_session_is_tried_again_later(ctest_t *test) {
    CHECK(test, start_server("", "", 0));
    CHECK(test, stop_server());
    CHECK(test, agent_open(&empty_list, "g", server.address));
    CHECK_EQ_U64(test, agent_next_at(), 0);
    CHECK_EQ_U64(test, agent_step(), agent_session_failed);
    uint64_t next = agent_next_at();
    CHECK(test, next > 0 && next < UINT64_MAX);
    CHECK_EQ_U64(test, agent_step(), agent_quiet);
    CHECK_EQ_U64(test, agent_next_at(), next);
    agent_wait(next);
    CHECK_EQ_U64(test, agent_step(), agent_session_failed);
    CHECK(test, agent_next_at() > next);
}

static void *wake_later(void *unused) {
    (void)unused;
    (void)usleep(wake_micros);
    agent_wake();
    return NULL;
}

static void a_wait_ends_with_a_wake(ctest_t *test) {
    pthread_t waker;
    CHECK(test, agent_open(&empty_list, NULL, "1.2.3.4:5"));
    CHECK_EQ_U64(test, agent_next_at(), UINT64_MAX);
    CHECK(test, pthread_create(&waker, NULL, wake_later, NULL) == 0);
    agent_wait(UINT64_MAX);
    CHECK(test, pthread_join(waker, NULL) == 0);
    agent_wake();
    agent_wait(UINT64_MAX);
    CHECK_EQ_U64(test, agent_report().faults, 0);
}

static void upload_posts_the_pieces_in_order(ctest_t *test) {
    static const char expected[] = "POST /g/replay HTTP/1.1";
    AgentBody pieces[agent_upload_pieces] = {{(const uint8_t *)"head", 4}, {(const uint8_t *)"-ring", 5}, {(const uint8_t *)"-wrap", 5}};
    CHECK(test, start_server("kept", NULL, 1));
    CHECK(test, agent_open(&empty_list, "g", server.address));
    CHECK(test, agent_upload(pieces, agent_upload_pieces));
    CHECK(test, stop_server());
    const char *body = strstr(server.requests[0], "\r\n\r\n");
    CHECK(test, strncmp(server.requests[0], expected, strlen(expected)) == 0);
    CHECK(test, strstr(server.requests[0], "Content-Length: 14\r\n") != NULL);
    CHECK(test, body != NULL && strcmp(body + 4, "head-ring-wrap") == 0);
    CHECK(test, agent_open(&empty_list, NULL, server.address));
    CHECK(test, !agent_upload(pieces, agent_upload_pieces));
}

CTEST_SUITE("agent", {"fetch_reads_the_reply_body", fetch_reads_the_reply_body},
            {"a_failed_session_is_tried_again_later", a_failed_session_is_tried_again_later},
            {"a_wait_ends_with_a_wake", a_wait_ends_with_a_wake},
            {"upload_posts_the_pieces_in_order", upload_posts_the_pieces_in_order},
            {"unusable_servers_fail_with_a_reason", unusable_servers_fail_with_a_reason},
            {"a_message_that_meets_a_full_outbox_does_not_stop_the_sending", a_message_that_meets_a_full_outbox_does_not_stop_the_sending},
            {"errors_that_find_no_room_are_told_once", errors_that_find_no_room_are_told_once},
            {"session_records_and_actions_round_trip", session_records_and_actions_round_trip})
