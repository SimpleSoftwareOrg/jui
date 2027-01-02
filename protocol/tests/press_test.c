#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

#define SURFACE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":"
#define TEXT ",\"component\":\"Text\",\"text\":\"T\"}]}}\n"
#define OLD_PAGE SURFACE "\"s\",\"components\":[{\"id\":\"root\"" TEXT
#define NEW_PAGE SURFACE "\"n\",\"components\":[{\"id\":\"title\"" TEXT
#define SIDE_PAGE SURFACE "\"side\",\"components\":[{\"id\":\"note\"" TEXT
#define DELETE "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":"
#define OLD_GONE DELETE "\"s\"}}\n"
#define NEW_GONE DELETE "\"n\"}}\n"
#define SIDE_GONE DELETE "\"side\"}}\n"
#define HALF "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"n\",\"path\":\"/a\",\"va"
#define HALF_REST "lue\":1}}\n"
#define SESSION "0123456789abcdef"

enum { action_room = 256, words = 256, delete_records = 2 };

typedef struct {
    uint32_t input;
    uint32_t seen;
    uint64_t digest;
} Press;

static Protocol protocol;
static Capture capture;
static uint64_t inbound[words];
static uint32_t inbound_used;

static void open_as(bool strict, const char *lines) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, strict, config.catalogs, 0);
    harness_reset(&capture);
    harness_run(&protocol, lines, 0, &capture);
    harness_reset(&capture);
    inbound_used = 0;
}

static void open_with(const char *lines) {
    open_as(false, lines);
}

static uint32_t core_saw(void) {
    return protocol.outbox.sequence - 1;
}

static uint32_t payload_of(uint8_t *payload) {
    static RecordsProgramWriter program;
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program, records_op_string, (const uint8_t *)"go", 2);
    records_program_emit(&program, records_op_object, 1, 0);
    return records_program_finish(&program, payload, action_room);
}

static void put(Press press) {
    uint8_t payload[action_room];
    uint32_t length = payload_of(payload);
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound + inbound_used, (uint32_t)sizeof inbound - inbound_used, press.input);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, press.input);
    action->surface = 0;
    action->component = 0;
    action->input = press.input;
    action->digest = press.digest;
    action->seen = press.seen;
    action->payload = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    inbound_used += writer.used;
}

static bool hand_over(void) {
    uint32_t length = inbound_used;
    inbound_used = 0;
    bool taken = protocol_receive(&protocol, (const uint8_t *)inbound, length) == length;
    harness_drain(&protocol, &capture);
    return taken;
}

static uint32_t lost_told(void) {
    uint32_t told = 0;
    const uint8_t *bytes = harness_records(&capture);
    uint32_t size = records_check(bytes, capture.records_used);
    for (uint32_t place = 0; size > 0; size = records_check(bytes + place, capture.records_used - place)) {
        RecordsError error = {.code = 0};
        memcpy(&error, bytes + place, size < sizeof error ? size : sizeof error);
        told += error.header.kind == records_kind_error && error.code == records_code_act_lost ? 1 : 0;
        place += size;
    }
    return told;
}

static void line_put(const char *surface, const char *component, const char *extensions) {
    input_put("{\"version\":\"1.0\",\"action\":{\"name\":\"go\",\"surfaceId\":\"");
    input_put(surface);
    input_put("\",\"sourceComponentId\":\"");
    input_put(component);
    input_put("\",\"timestamp\":\"1970-01-01T00:00:00.000Z\",\"context\":{}");
    input_put(extensions);
    input_put("}}\n");
}

static bool sent_lines(void) {
    return capture.json_used == input_length() && memcmp(capture.json, input_text(), input_length()) == 0;
}

#define EXTENSIONS ",\"metadata\":{\"extensions\":{"
#define DIGEST "\"org_simplesoftware_jui_digest\":\"" SESSION "\""
#define PRESS "\"org_simplesoftware_jui_press\":\""
#define END "\"}}"

static const uint64_t session = 0x0123456789abcdefull;

static void two_presses_held_back_keep_their_own_numbers(ctest_t *test) {
    open_with(OLD_PAGE);
    protocol_press_session(&protocol, session);
    put((Press){7, core_saw(), 0});
    put((Press){10, core_saw(), session});
    CHECK(test, hand_over());
    input_start();
    line_put("s", "root", EXTENSIONS PRESS SESSION "-7" END);
    line_put("s", "root", EXTENSIONS DIGEST "," PRESS SESSION "-10" END);
    CHECK(test, sent_lines());
}

static void the_number_has_the_form_the_reader_expects(ctest_t *test) {
    static const uint64_t sessions[] = {1, UINT64_MAX, 0xffull};
    static const uint32_t inputs[] = {0, UINT32_MAX, 90};
    static const char *const endings[] = {(EXTENSIONS PRESS "0000000000000001-0" END), (EXTENSIONS PRESS "ffffffffffffffff-4294967295" END),
                                          (EXTENSIONS PRESS "00000000000000ff-90" END)};
    open_with(OLD_PAGE);
    input_start();
    for (uint32_t i = 0; i < sizeof inputs / sizeof inputs[0]; i++) {
        protocol_press_session(&protocol, sessions[i]);
        put((Press){inputs[i], core_saw(), 0});
        CHECK(test, hand_over());
        line_put("s", "root", endings[i]);
    }
    CHECK(test, sent_lines());
}

static void an_action_without_a_session_keeps_its_bytes(ctest_t *test) {
    open_with(OLD_PAGE);
    put((Press){7, core_saw(), 0});
    put((Press){8, core_saw(), session});
    CHECK(test, hand_over());
    input_start();
    line_put("s", "root", "");
    line_put("s", "root", EXTENSIONS DIGEST "}}");
    CHECK(test, sent_lines());
}

static void the_number_stands_before_what_the_host_adds(ctest_t *test) {
    static const char extensions[] = "{\"extensions\":{\"com_example\":1}}";
    open_with(OLD_PAGE);
    protocol_press_session(&protocol, session);
    CHECK_EQ_U64(test, protocol_action_metadata(&protocol, 7, (const uint8_t *)extensions, sizeof extensions - 1), 0);
    put((Press){7, core_saw(), session});
    CHECK(test, hand_over());
    input_start();
    line_put("s", "root", EXTENSIONS DIGEST "," PRESS SESSION "-7\",\"com_example\":1}}");
    CHECK(test, sent_lines());
}

static void a_new_connection_keeps_the_number(ctest_t *test) {
    open_with(OLD_PAGE);
    protocol_press_session(&protocol, session);
    CHECK(test, protocol_close_surfaces(&protocol));
    harness_run(&protocol, NEW_PAGE, 0, &capture);
    put((Press){12, core_saw(), 0});
    CHECK(test, hand_over());
    input_start();
    line_put("n", "title", EXTENSIONS PRESS SESSION "-12" END);
    CHECK(test, sent_lines());
}

static void a_press_on_a_deleted_page_is_no_press_on_the_new_one(ctest_t *test) {
    open_with(OLD_PAGE);
    uint32_t old = core_saw();
    harness_run(&protocol, OLD_GONE NEW_PAGE, 0, &capture);
    CHECK(test, protocol.surfaces.active[0]);
    put((Press){7, old, 0});
    put((Press){8, core_saw(), 0});
    CHECK(test, hand_over());
    input_start();
    line_put("n", "title", "");
    CHECK(test, sent_lines());
    CHECK_EQ_U64(test, lost_told(), 1);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void a_press_after_a_restart_is_told_before_the_new_page(ctest_t *test) {
    open_with(OLD_PAGE);
    uint32_t old = core_saw();
    CHECK(test, protocol_close_surfaces(&protocol));
    harness_drain(&protocol, &capture);
    put((Press){7, old, 0});
    put((Press){8, old, 0});
    CHECK(test, hand_over());
    CHECK_EQ_U64(test, lost_told(), 2);
    CHECK_EQ_U64(test, capture.json_used, 0);
    harness_run(&protocol, NEW_PAGE, 0, &capture);
    put((Press){9, old + delete_records, 0});
    CHECK(test, hand_over());
    CHECK_EQ_U64(test, lost_told(), 3);
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static void a_lost_press_waits_for_the_end_of_a_message(ctest_t *test) {
    open_with(OLD_PAGE);
    uint32_t old = core_saw();
    harness_run(&protocol, OLD_GONE NEW_PAGE, 0, &capture);
    harness_feed(&protocol, (const uint8_t *)HALF, sizeof HALF - 1, &capture);
    put((Press){7, old, 0});
    CHECK(test, hand_over());
    CHECK_EQ_U64(test, lost_told(), 0);
    harness_feed(&protocol, (const uint8_t *)HALF_REST, sizeof HALF_REST - 1, &capture);
    CHECK_EQ_U64(test, lost_told(), 1);
    CHECK_EQ_U64(test, protocol.errors, 0);
    harness_run(&protocol, NEW_GONE, 0, &capture);
    CHECK_EQ_U64(test, lost_told(), 1);
}

static uint32_t told_input(uint32_t place) {
    const uint8_t *bytes = harness_records(&capture);
    uint32_t left = place;
    uint32_t size = records_check(bytes, capture.records_used);
    for (uint32_t offset = 0; size > 0; size = records_check(bytes + offset, capture.records_used - offset)) {
        RecordsError error = {.code = 0};
        memcpy(&error, bytes + offset, size < sizeof error ? size : sizeof error);
        bool lost = error.header.kind == records_kind_error && error.code == records_code_act_lost;
        if (lost && left == 0) {
            return error.header.cause;
        }
        left -= lost ? 1 : 0;
        offset += size;
    }
    return UINT32_MAX;
}

static void a_lost_press_is_told_with_its_own_number(ctest_t *test) {
    open_with(OLD_PAGE);
    uint32_t old = core_saw();
    harness_run(&protocol, OLD_GONE NEW_PAGE, 0, &capture);
    harness_feed(&protocol, (const uint8_t *)HALF, sizeof HALF - 1, &capture);
    put((Press){7, old, 0});
    put((Press){9, old, 0});
    CHECK(test, hand_over());
    harness_feed(&protocol, (const uint8_t *)HALF_REST, sizeof HALF_REST - 1, &capture);
    CHECK_EQ_U64(test, lost_told(), 2);
    CHECK_EQ_U64(test, told_input(0), 7);
    CHECK_EQ_U64(test, told_input(1), 9);
    CHECK(test, protocol_act_lost(&protocol));
    harness_drain(&protocol, &capture);
    CHECK_EQ_U64(test, told_input(2), 0);
}

static void more_lost_presses_than_can_be_kept_are_told_without_a_number(ctest_t *test) {
    open_with(OLD_PAGE);
    uint32_t old = core_saw();
    harness_run(&protocol, OLD_GONE NEW_PAGE, 0, &capture);
    harness_feed(&protocol, (const uint8_t *)HALF, sizeof HALF - 1, &capture);
    for (uint32_t i = 0; i < protocol_unsent_cap + 2; i++) {
        put((Press){i + 1, old, 0});
        CHECK(test, hand_over());
    }
    harness_feed(&protocol, (const uint8_t *)HALF_REST, sizeof HALF_REST - 1, &capture);
    CHECK_EQ_U64(test, lost_told(), protocol_unsent_cap + 1);
    CHECK_EQ_U64(test, told_input(protocol_unsent_cap - 1), protocol_unsent_cap);
    CHECK_EQ_U64(test, told_input(protocol_unsent_cap), 0);
}

static void a_press_on_a_page_that_stands_outlives_the_others(ctest_t *test) {
    open_with(OLD_PAGE SIDE_PAGE);
    uint32_t old = core_saw();
    harness_run(&protocol, SIDE_GONE SIDE_PAGE, 0, &capture);
    put((Press){7, old, 0});
    CHECK(test, hand_over());
    input_start();
    line_put("s", "root", "");
    CHECK(test, sent_lines());
    CHECK_EQ_U64(test, lost_told(), 0);
}

static void error_put(uint32_t seen) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, (uint32_t)sizeof inbound, 1);
    RecordsError *error = records_writer_start(&writer, records_kind_error, seen);
    error->code = records_code_data_error;
    error->surface = 0;
    error->component = RECORDS_NONE;
    (void)records_writer_finish(&writer);
    inbound_used = writer.used;
}

static void an_error_of_a_deleted_page_names_no_new_page(ctest_t *test) {
    open_with(OLD_PAGE);
    uint32_t old = core_saw();
    harness_run(&protocol, OLD_GONE NEW_PAGE, 0, &capture);
    error_put(old);
    CHECK(test, hand_over());
    CHECK_EQ_U64(test, capture.json_used, 0);
    CHECK_EQ_U64(test, lost_told(), 0);
    error_put(core_saw());
    CHECK(test, hand_over());
    CHECK(test, capture_has(&capture, "\"surfaceId\":\"n\""));
}

static void zero_is_no_number_of_a_session(ctest_t *test) {
    open_with(OLD_PAGE);
    protocol_press_session(&protocol, 0);
    put((Press){7, core_saw(), 0});
    CHECK(test, hand_over());
    input_start();
    line_put("s", "root", "");
    CHECK(test, sent_lines());
}

#define ANSWERED "{\"version\":\"1.0\",\"juiAnswered\":{\"press\":\""
#define ANSWER_7 ANSWERED SESSION "-7\"}}"

static void press_in_session(bool strict, uint32_t input) {
    open_as(strict, OLD_PAGE);
    protocol_press_session(&protocol, session);
    put((Press){input, core_saw(), 0});
    (void)hand_over();
    harness_reset(&capture);
}

static void whoever_writes_a_number_understands_the_answer(ctest_t *test) {
    for (uint32_t strict = 0; strict < 2; strict++) {
        press_in_session(strict == 1, 7);
        harness_run(&protocol, ANSWER_7 "\n", 0, &capture);
        CHECK_EQ_STR(test, harness_describe(&capture), "answered 7\ncommit 1\n");
        CHECK_EQ_U64(test, capture.json_used, 0);
        CHECK_EQ_U64(test, protocol.errors, 0);
    }
}

static void only_a_press_that_this_session_sent_is_answered(ctest_t *test) {
    static const char *const others[] = {ANSWERED "fedcba9876543210-7\"}}\n", ANSWERED SESSION "-8\"}}\n", ANSWERED SESSION "-2147483647\"}}\n"};
    for (uint32_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        press_in_session(true, 7);
        harness_run(&protocol, others[i], 0, &capture);
        CHECK_EQ_U64(test, capture.records_used, 0);
        CHECK_EQ_U64(test, capture.json_used, 0);
        CHECK_EQ_U64(test, protocol.errors, 0);
    }
}

static void before_the_first_press_no_number_is_known(ctest_t *test) {
    for (uint32_t numbered = 0; numbered < 2; numbered++) {
        open_with(OLD_PAGE);
        protocol_press_session(&protocol, numbered == 1 ? session : 0);
        harness_run(&protocol, ANSWERED SESSION "-0\"}}\n" ANSWERED "0000000000000000-0\"}}\n", 0, &capture);
        CHECK_EQ_U64(test, capture.records_used, 0);
        CHECK_EQ_U64(test, protocol.errors, 0);
    }
}

static void the_numbers_go_on_past_the_highest(ctest_t *test) {
    press_in_session(true, UINT32_MAX);
    put((Press){3, core_saw(), 0});
    CHECK(test, hand_over());
    harness_reset(&capture);
    harness_run(&protocol, ANSWERED SESSION "-4294967295\"}}\n" ANSWERED SESSION "-4\"}}\n" ANSWERED SESSION "-3\"}}\n", 0, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture), "answered 4294967295\ncommit 1\nanswered 3\ncommit 2\n");
}

static void a_broken_number_is_refused(ctest_t *test) {
    static const char *const broken[] = {"\"\"", "7", "null", "[\"" SESSION "-7\"]", "\"" SESSION "\"", "\"" SESSION "-\"", "\"" SESSION "_7\"",
                                         "\"" SESSION "-07\"", "\"" SESSION "-4294967296\"", "\"" SESSION "-99999999999\"", "\"" SESSION "-a\"",
                                         "\"0123456789ABCDEF-7\"", "\"0123456789abcde-77\"", "\"0123456789abcdeg-7\"", "\"" SESSION "--7\""};
    for (uint32_t i = 0; i < sizeof broken / sizeof broken[0]; i++) {
        press_in_session(false, 7);
        input_start();
        input_put("{\"version\":\"1.0\",\"juiAnswered\":{\"press\":");
        input_put(broken[i]);
        input_put("}}\n");
        harness_run(&protocol, input_text(), 0, &capture);
        CHECK_EQ_U64(test, capture.records_used, 0);
        CHECK(test, capture_has(&capture, "\"code\":\"VALIDATION_FAILED\"") && capture_has(&capture, "\"path\":\"/press"));
        CHECK_EQ_U64(test, protocol.errors, 1);
    }
}

static void an_answer_needs_its_number(ctest_t *test) {
    press_in_session(false, 7);
    harness_run(&protocol, "{\"version\":\"1.0\",\"juiAnswered\":{}}\n", 0, &capture);
    CHECK_EQ_U64(test, capture.records_used, 0);
    CHECK(test, capture_has(&capture, "\"path\":\"/press\",\"message\":\"press is required\""));
}

static void an_answer_comes_after_the_changes_of_its_batch(ctest_t *test) {
    static const char batch[] = "[{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"value\":1}}," ANSWER_7 "]\n";
    press_in_session(true, 7);
    harness_lazy(&protocol, (const uint8_t *)batch, sizeof batch - 1, &capture);
    harness_drain(&protocol, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture), "write 0 '/a' 1\ncommit 1\nanswered 7\ncommit 2\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
}

CTEST_SUITE("press",
            {"zero_is_no_number_of_a_session", zero_is_no_number_of_a_session},
            {"whoever_writes_a_number_understands_the_answer", whoever_writes_a_number_understands_the_answer},
            {"only_a_press_that_this_session_sent_is_answered", only_a_press_that_this_session_sent_is_answered},
            {"before_the_first_press_no_number_is_known", before_the_first_press_no_number_is_known},
            {"the_numbers_go_on_past_the_highest", the_numbers_go_on_past_the_highest},
            {"a_broken_number_is_refused", a_broken_number_is_refused},
            {"an_answer_needs_its_number", an_answer_needs_its_number},
            {"an_answer_comes_after_the_changes_of_its_batch", an_answer_comes_after_the_changes_of_its_batch},
            {"an_error_of_a_deleted_page_names_no_new_page", an_error_of_a_deleted_page_names_no_new_page},
            {"two_presses_held_back_keep_their_own_numbers", two_presses_held_back_keep_their_own_numbers},
            {"the_number_has_the_form_the_reader_expects", the_number_has_the_form_the_reader_expects},
            {"an_action_without_a_session_keeps_its_bytes", an_action_without_a_session_keeps_its_bytes},
            {"the_number_stands_before_what_the_host_adds", the_number_stands_before_what_the_host_adds},
            {"a_new_connection_keeps_the_number", a_new_connection_keeps_the_number},
            {"a_press_on_a_deleted_page_is_no_press_on_the_new_one", a_press_on_a_deleted_page_is_no_press_on_the_new_one},
            {"a_press_after_a_restart_is_told_before_the_new_page", a_press_after_a_restart_is_told_before_the_new_page},
            {"a_lost_press_waits_for_the_end_of_a_message", a_lost_press_waits_for_the_end_of_a_message},
            {"a_lost_press_is_told_with_its_own_number", a_lost_press_is_told_with_its_own_number},
            {"more_lost_presses_than_can_be_kept_are_told_without_a_number", more_lost_presses_than_can_be_kept_are_told_without_a_number},
            {"a_press_on_a_page_that_stands_outlives_the_others", a_press_on_a_page_that_stands_outlives_the_others})
