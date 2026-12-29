#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

#define CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Button\"}]}}\n"
#define APPEND "{\"version\":\"1.0\",\"juiAppendLog\":{"
#define CREATED "hello\ncatalog 0 0 ''\ncreate 0 0 0 's' ''\ncomponent 0 0 0 - 0 'root' 'Button'\ncommit 0\n"
#define BREAK "\"message\":\"A log line must not hold a line break or U+0000\""
#define NOT_STRINGS "\"message\":\"lines must be an array of strings\""

static void run(bool strict, const char *input) {
    harness_open(&protocol, strict, NULL, 0);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static void append_writes_one_record(ctest_t *test) {
    static const char input[] = CREATE APPEND "\"surfaceId\":\"s\",\"componentId\":\"root\",\"lines\":[\"$ make\",\"cc -c main.c\"]}}\n";
    for (uint32_t strict = 0; strict < 2; strict++) {
        run(strict == 1, input);
        CHECK_EQ_STR(test, harness_describe(&capture), CREATED "log 0 0 2 '$ make' 'cc -c main.c'\ncommit 1\n");
        CHECK_EQ_U64(test, protocol.errors, 0);
    }
}

static void clear_and_empty_lines(ctest_t *test) {
    run(false, CREATE APPEND "\"surfaceId\":\"s\",\"componentId\":\"root\",\"lines\":[\"\",\"x\"],\"clear\":true}}\n" APPEND
               "\"surfaceId\":\"s\",\"componentId\":\"root\",\"lines\":[],\"clear\":false}}\n");
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED "log 0 0 2 clear '' 'x'\ncommit 1\nlog 0 0 0\ncommit 2\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void fields_come_in_any_order(ctest_t *test) {
    run(false, CREATE APPEND "\"lines\":[\"a\"],\"componentId\":\"root\",\"surfaceId\":\"s\"}}\n");
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED "log 0 0 1 'a'\ncommit 1\n");
}

static const char *const log_refusals[][2] = {
    {"\"componentId\":\"root\",\"lines\":\"a\"", "\"/lines\"," NOT_STRINGS},
    {"\"componentId\":\"root\",\"lines\":[\"a\",3]", "\"/lines/1\"," NOT_STRINGS},
    {"\"componentId\":\"root\",\"lines\":[[\"a\"]]", "\"/lines/0\"," NOT_STRINGS},
    {"\"componentId\":\"root\",\"lines\":[\"a\\nb\"]", "\"/lines/0\"," BREAK},
    {"\"componentId\":\"root\",\"lines\":[\"ok\",\"a\\rb\"]", "\"/lines/1\"," BREAK},
    {"\"componentId\":\"root\",\"lines\":[\"a\\u0000b\"]", "\"/lines/0\"," BREAK},
    {"\"lines\":[\"a\"]", "\"/componentId\",\"message\":\"componentId is required\""},
    {"\"componentId\":\"root\"", "\"/lines\",\"message\":\"lines is required\""},
    {"\"componentId\":7,\"lines\":[\"a\"]", "\"/componentId\",\"message\":\"componentId must be a string\""},
    {"\"componentId\":\"root\",\"lines\":[\"a\"],\"clear\":1", "\"/clear\",\"message\":\"clear must be a boolean\""},
};

static void refusals_name_the_field(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof log_refusals / sizeof log_refusals[0]; i++) {
        input_start();
        input_put(CREATE APPEND "\"surfaceId\":\"s\",");
        input_put(log_refusals[i][0]);
        input_put("}}\n");
        run(false, input_text());
        CHECK(test, capture_has(&capture, "{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":"));
        CHECK(test, capture_has(&capture, log_refusals[i][1]));
        CHECK_EQ_U64(test, protocol.errors, 1);
        CHECK_EQ_STR(test, harness_describe(&capture), CREATED);
    }
}

static void inactive_surface_is_an_integrity_error(ctest_t *test) {
    run(false, CREATE APPEND "\"surfaceId\":\"t\",\"componentId\":\"root\",\"lines\":[\"a\"]}}\n");
    CHECK(test, capture_has(&capture, "{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"t\",\"path\":\"/surfaceId\","
                                      "\"message\":\"Surface is not active; send createSurface first\"}"));
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED);
}

static void unknown_fields_follow_the_mode(ctest_t *test) {
    static const char input[] = CREATE APPEND "\"surfaceId\":\"s\",\"componentId\":\"root\",\"lines\":[\"a\"],\"extra\":1}}\n";
    run(false, input);
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED "log 0 0 1 'a'\ncommit 1\n");
    run(true, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/extra\",\"message\":\"Unknown message field\""));
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED);
}

static const uint32_t long_lines = 9;
static const uint32_t too_many_lines = 20;

static void put_long_lines(uint32_t count) {
    input_start();
    input_put(CREATE APPEND "\"lines\":[");
    for (uint32_t i = 0; i < count; i++) {
        input_put(i == 0 ? "\"" : ",\"");
        input_repeat("abcdefghij", 800);
        input_put("\"");
    }
    input_put("],\"clear\":true,\"componentId\":\"root\",\"surfaceId\":\"s\"}}\n");
    run(false, input_text());
}

static void lines_past_one_record_go_in_parts(ctest_t *test) {
    put_long_lines(long_lines);
    CHECK_EQ_U64(test, protocol.errors, 0);
    const uint8_t *bytes = harness_records(&capture);
    uint32_t lines = 0;
    uint32_t parts = 0;
    RecordsHeader header;
    for (uint32_t place = 0; place < capture.records_used; place += header.length) {
        memcpy(&header, bytes + place, sizeof header);
        if (header.kind == records_kind_log_append) {
            RecordsLogAppend record;
            memcpy(&record, bytes + place, sizeof record);
            lines += record.count;
            CHECK_EQ_U64(test, record.surface, 0);
            CHECK_EQ_U64(test, record.component, 0);
            CHECK_EQ_U64(test, record.flags, parts == 0 ? records_log_clear : 0);
            parts++;
        }
    }
    CHECK_EQ_U64(test, lines, long_lines);
    CHECK_EQ_U64(test, parts, 3);
}

static void lines_past_one_message_are_refused(ctest_t *test) {
    put_long_lines(too_many_lines);
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK(test, capture_has(&capture, "\"path\":\"/lines\",\"message\":\"Lines exceed what one message holds\""));
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED);
}

CTEST_SUITE("log", {"append_writes_one_record", append_writes_one_record}, {"clear_and_empty_lines", clear_and_empty_lines},
            {"fields_come_in_any_order", fields_come_in_any_order}, {"refusals_name_the_field", refusals_name_the_field},
            {"inactive_surface_is_an_integrity_error", inactive_surface_is_an_integrity_error},
            {"unknown_fields_follow_the_mode", unknown_fields_follow_the_mode},
            {"lines_past_one_record_go_in_parts", lines_past_one_record_go_in_parts},
            {"lines_past_one_message_are_refused", lines_past_one_message_are_refused})
