#define _GNU_SOURCE 1

#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/random.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "platform/linux/transport/tests/server.h"
#include "platform/linux/transport/tools/describe.h"
#include "platform/linux/transport/transport.h"
#include "records/records.h"

enum { text_bytes = 65536, line_bytes = 512, pump_limit = 400, address_bytes = 128, digits = 16, press_input = 7, random_system = 0, random_no = 1, random_zero = 2, random_given = 3 };

static Transport transport;
static TestServer server;
static DescribeLine line;
static char text[text_bytes];
static uint32_t text_used;
static char answer[line_bytes];
static uint32_t random_source;
static uint32_t random_asked;
static uint64_t inbound[line_bytes];
static uint8_t payload[line_bytes];
static RecordsProgramWriter program;

static const char create_line[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":\"T\"}]}}\n";
static const char press_key[] = "\"org_simplesoftware_jui_press\":\"";
static const char plain_action[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"press\",\"surfaceId\":\"main\",\"sourceComponentId\":\"root\","
                                   "\"timestamp\":\"1970-01-01T00:00:01.000Z\",\"context\":{}}}\n";

ssize_t getrandom(void *buffer, size_t length, unsigned int flags) {
    random_asked++;
    if (random_source == random_system) {
        return syscall(SYS_getrandom, buffer, length, flags);
    }
    if (random_source == random_no) {
        return -1;
    }
    uint8_t *bytes = buffer;
    for (size_t i = 0; i < length; i++) {
        bytes[i] = random_source == random_given ? (uint8_t)(i + 1) : 0;
    }
    return (ssize_t)length;
}

static void drain(void) {
    uint32_t length = 0;
    const uint8_t *bytes = transport_records(&transport, &length);
    uint32_t place = 0;
    for (uint32_t size = 1; place < length && size > 0; place += size) {
        size = describe_record(bytes + place, length - place, &line);
        if (size > 0 && text_used + line.length + 2 < text_bytes) {
            memcpy(text + text_used, line.text, line.length);
            text_used += line.length;
            text[text_used++] = '\n';
            text[text_used] = 0;
        }
    }
    transport_records_drained(&transport, place);
}

static bool pump_until(bool (*done)(void)) {
    static const uint64_t now = 1000000;
    for (uint32_t i = 0; i < pump_limit && !done(); i++) {
        struct pollfd watched[4];
        uint32_t count = transport_descriptors(&transport, watched, 2);
        watched[count] = (struct pollfd){server.listener, POLLIN, 0};
        watched[count + 1] = (struct pollfd){server.peer, POLLIN, 0};
        (void)poll(watched, count + 2, 5);
        transport_step(&transport, now);
        server_poll(&server);
        drain();
    }
    return done();
}

static bool got_head(void) {
    return server_head_length(&server) > 0;
}

static bool ended(void) {
    return transport_status(&transport)->state == transport_state_ended;
}

static bool posted(void) {
    uint32_t head = server_head_length(&server);
    return server.accepted == 2 && head > 0 && server.used > head && server.request[server.used - 1] == '\n';
}

static bool settled(void) {
    return transport_status(&transport)->actions_sent == 1;
}

static void say(const char *body) {
    char head[address_bytes];
    (void)snprintf(head, sizeof head, "HTTP/1.1 200 OK\r\nContent-Type: application/jsonl\r\nContent-Length: %zu\r\n\r\n", strlen(body));
    (void)server_say(&server, head);
    (void)server_say(&server, body);
}

static bool page_open(bool strict, uint32_t source) {
    static char stream_url[address_bytes];
    static char action_url[address_bytes];
    text_used = 0;
    text[0] = 0;
    random_asked = 0;
    random_source = source;
    bool listening = server_open(&server);
    (void)snprintf(stream_url, sizeof stream_url, "http://127.0.0.1:%u/s", server.port);
    (void)snprintf(action_url, sizeof action_url, "http://127.0.0.1:%u/actions", server.port);
    TransportConfig config = {stream_url, action_url, {strict, NULL, 0}, 0, 0, 0};
    return listening && transport_open(&transport, &config);
}

static void page_close(void) {
    server_close(&server);
    transport_close(&transport);
    random_source = random_system;
}

static uint32_t press_record(void) {
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program, records_op_string, (const uint8_t *)"press", 5);
    records_program_emit(&program, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&program, payload, sizeof payload);
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, sizeof inbound, 1);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, 0);
    action->input = press_input;
    action->time = 1000;
    action->seen = 1;
    action->payload = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    return writer.used;
}

static const char *press_line(void) {
    if (!pump_until(got_head)) {
        return "";
    }
    say(create_line);
    bool shown = pump_until(ended);
    uint32_t length = press_record();
    bool sent = shown && transport_send(&transport, (const uint8_t *)inbound, length) == length && pump_until(posted);
    server.request[server.used] = 0;
    return sent ? (const char *)server.request + server_head_length(&server) : "";
}

static void whoever_writes_a_number_understands_the_answer(ctest_t *test) {
    for (uint32_t strict = 0; strict < 2; strict++) {
        CHECK(test, page_open(strict == 1, random_system));
        CHECK(test, transport_number_presses(&transport));
        const char *number = strstr(press_line(), press_key);
        CHECK(test, number != NULL);
        (void)snprintf(answer, sizeof answer, "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\"%.*s\"}}\n", digits + 2,
                       number != NULL ? number + sizeof press_key - 1 : "");
        text_used = 0;
        say(answer);
        CHECK(test, pump_until(settled));
        CHECK_EQ_STR(test, text, "answered 7\ncommit 1\n");
        CHECK_EQ_U64(test, transport.protocol.errors, 0);
        page_close();
    }
}

static void the_number_of_the_session_is_the_random_one_of_the_system(ctest_t *test) {
    CHECK(test, page_open(false, random_given));
    CHECK(test, transport_number_presses(&transport));
    CHECK_EQ_U64(test, random_asked, 1);
    CHECK_EQ_U64(test, transport.protocol.press.session, 0x0807060504030201ull);
    CHECK(test, strstr(press_line(), "\"org_simplesoftware_jui_press\":\"0807060504030201-7\"") != NULL);
    page_close();
}

static void without_a_random_number_the_page_works_as_before(ctest_t *test) {
    static const uint32_t sources[] = {random_no, random_zero};
    for (uint32_t i = 0; i < sizeof sources / sizeof sources[0]; i++) {
        CHECK(test, page_open(false, sources[i]));
        CHECK(test, !transport_number_presses(&transport));
        CHECK_EQ_STR(test, press_line(), plain_action);
        CHECK_EQ_U64(test, transport.protocol.errors, 0);
        page_close();
    }
}

CTEST_SUITE("answered",
            {"whoever_writes_a_number_understands_the_answer", whoever_writes_a_number_understands_the_answer},
            {"the_number_of_the_session_is_the_random_one_of_the_system", the_number_of_the_session_is_the_random_one_of_the_system},
            {"without_a_random_number_the_page_works_as_before", without_a_random_number_the_page_works_as_before})
