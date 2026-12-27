#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;
static uint64_t inbound[512];
static uint8_t program[512];
static RecordsProgramWriter writer_program;
static uint32_t agent_seen;

static const char agent_strings[] = "Text\000ask\000q\000secret\000confirm\000fill\000o\000x\000\"d\"\000false";
static const CatalogType agent_types[] = {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty agent_properties[] = {{9, catalog_kind_string, catalog_property_required, 0, 0, catalog_slot_none},
                                                   {9, catalog_kind_string, 0, 0, 0, catalog_slot_none},
                                                   {31, catalog_kind_object, 0, 3, 1, catalog_slot_none},
                                                   {33, catalog_kind_any, 0, 0, 0, catalog_slot_none}};
static const uint16_t agent_defaults[] = {0, 36, 0, 40};
static const CatalogFunction agent_functions[] = {
    {5, catalog_kind_any, catalog_function_renderer | catalog_function_agent | catalog_function_closed, 0, 1},
    {11, catalog_kind_any, catalog_function_agent, 0, 0},
    {18, catalog_kind_any, catalog_function_renderer | catalog_function_activation, 0, 0},
    {26, catalog_kind_any, catalog_function_renderer | catalog_function_agent, 1, 2},
};
static const ProtocolCatalog agents = {"agents", "1.0", agent_strings, NULL, agent_types, agent_properties, agent_functions, 1, 4, 0, NULL, 0,
                                       "{\"catalogId\":\"agents\"}", NULL, agent_defaults, NULL, NULL, 0};
static const ProtocolCatalog *const agent_list[] = {&agents};

#define CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"agents\"}}\n"
#define GONE "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n"
#define HALF "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a\",\"va"
#define HALF_REST "lue\":1}}\n"
#define SYNCED "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"agents\",\"sendDataModel\":true}}\n"
#define RESPONSE "{\"version\":\"1.0\",\"agentFunctionResponse\":{"

static void start(const char *input) {
    agent_seen = 0;
    harness_open(&protocol, true, agent_list, 1);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
    harness_reset(&capture);
}

static uint32_t ask_program(const char *function, const char *value) {
    records_program_reset(&writer_program);
    if (value != NULL) {
        records_program_text(&writer_program, records_op_string, (const uint8_t *)"q", 1);
        records_program_text(&writer_program, records_op_string, (const uint8_t *)value, (uint32_t)strlen(value));
    }
    records_program_emit(&writer_program, records_op_object, value != NULL ? 1 : 0, 0);
    records_program_text(&writer_program, records_op_call, (const uint8_t *)function, (uint32_t)strlen(function));
    records_program_resolve(&writer_program, RECORDS_NO_CATALOG, RECORDS_NONE);
    return records_program_finish(&writer_program, program, sizeof program);
}

static uint32_t agent_flags;

static uint32_t agent_call(const char *call_id, uint32_t program_length) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, sizeof inbound, 1);
    RecordsAgentCall *call = records_writer_start(&writer, records_kind_agent_call, agent_seen);
    if (call != NULL) {
        call->surface = 0;
        call->flags = agent_flags;
        call->call_id = records_writer_tail(&writer, call_id, (uint32_t)strlen(call_id));
        call->program = records_writer_tail(&writer, program, program_length);
    }
    return records_writer_finish(&writer);
}

static uint32_t send_call(const char *call_id, const char *function, const char *value) {
    uint32_t length = agent_call(call_id, ask_program(function, value));
    uint32_t used = protocol_receive(&protocol, (const uint8_t *)inbound, length);
    harness_drain(&protocol, &capture);
    return used == length ? length : 0;
}

static void calls_reach_the_agent(ctest_t *test) {
    start(CREATE);
    CHECK(test, send_call("a1", "ask", "why") > 0);
    static const char expected[] = "{\"version\":\"1.0\",\"callAgentFunction\":{\"surfaceId\":\"s\",\"functionCallId\":\"a1\","
                                   "\"callFunction\":{\"@call\":\"ask\",\"catalogId\":\"agents\",\"args\":{\"q\":\"why\"}}}}\n";
    CHECK_EQ_MEM(test, capture.json, capture.json_used, expected, strlen(expected));
    CHECK_EQ_U64(test, protocol.calls.used, 1);
    harness_run(&protocol, RESPONSE "\"functionCallId\":\"a1\",\"value\":{\"@call\":[1,\"x\"]}}}\n", 0, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture), "result 0 'a1' [ s:@call n:1 s:x list:2 object:1 ]\ncommit 1\n");
    CHECK_EQ_U64(test, protocol.calls.used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void agent_errors_reach_the_core(ctest_t *test) {
    start(CREATE);
    CHECK(test, send_call("a2", "other", NULL) > 0);
    CHECK(test, capture_has(&capture, "\"@call\":\"other\",\"catalogId\":\"agents\",\"args\":{}"));
    harness_reset(&capture);
    harness_run(&protocol, RESPONSE "\"functionCallId\":\"a2\",\"error\":{\"code\":\"UNKNOWN_FUNCTION\",\"message\":\"m\"}}}\n"
                           RESPONSE "\"functionCallId\":\"a2\",\"value\":1}}\n", 0, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture), "result 7 'a2' 'm'\ncommit 1\n");
    CHECK(test, send_call("a3", "other", NULL) > 0);
    harness_reset(&capture);
    harness_run(&protocol, RESPONSE "\"functionCallId\":\"a3\",\"error\":{\"message\":\"n\",\"code\":\"ODD\"}}}\n", 0, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture), "result 7 'a3' 'n'\ncommit 2\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void refusals_answer_the_core(ctest_t *test) {
    start(CREATE);
    CHECK(test, send_call("r1", "secret", NULL) > 0);
    CHECK(test, send_call("r2", "ask", NULL) > 0);
    CHECK(test, send_call("r3", "@index", NULL) > 0);
    CHECK(test, send_call("r4", "ask", "ok") > 0);
    CHECK(test, send_call("r4", "ask", "again") > 0);
    CHECK_EQ_STR(test, harness_describe(&capture), "result 7 'r1' 'Function 'secret' is agentOnly and cannot be called by the renderer'\ncommit 1\n"
                                                   "result 7 'r2' 'Validation failed for function 'ask': Function call is missing a "
                                                   "required argument'\ncommit 2\n"
                                                   "result 7 'r3' 'System functions are not routed to the agent'\ncommit 3\n"
                                                   "result 7 'r4' 'functionCallId is already pending'\ncommit 4\n");
    CHECK_EQ_U64(test, protocol.calls.used, 1);
    harness_run(&protocol, GONE, 0, &capture);
    CHECK_EQ_U64(test, protocol.calls.used, 0);
    harness_reset(&capture);
    CHECK(test, send_call("r5", "ask", "late") > 0);
    CHECK_EQ_STR(test, harness_describe(&capture), "result 7 'r5' 'Surface is not active'\ncommit 6\n");
}

static void the_pending_table_is_capped(ctest_t *test) {
    start(CREATE);
    char ident[8] = "p00";
    for (uint32_t i = 0; i < protocol_pending_call_cap; i++) {
        ident[1] = (char)('0' + i / 10);
        ident[2] = (char)('0' + i % 10);
        CHECK(test, send_call(ident, "ask", "x") > 0);
    }
    harness_reset(&capture);
    CHECK(test, send_call("over", "ask", "x") > 0);
    CHECK_EQ_STR(test, harness_describe(&capture), "result 7 'over' 'Too many pending agent function calls'\ncommit 1\n");
    CHECK_EQ_U64(test, protocol.calls.used, protocol_pending_call_cap);
    CHECK_EQ_U64(test, protocol_limits[protocol_limit_pending_calls].value, protocol_pending_call_cap);
}

static void bad_responses_are_errors(ctest_t *test) {
    start(CREATE);
    CHECK(test, send_call("b1", "ask", "x") > 0);
    harness_reset(&capture);
    harness_run(&protocol, RESPONSE "\"value\":1}}\n" RESPONSE "\"functionCallId\":\"b1\"}}\n"
                           RESPONSE "\"functionCallId\":\"b1\",\"error\":{\"code\":7}}}\n"
                           RESPONSE "\"functionCallId\":\"unknown\",\"value\":1}}\n", 0, &capture);
    CHECK_EQ_U64(test, protocol.errors, 3);
    CHECK(test, capture_has(&capture, "\"message\":\"functionCallId is required\""));
    CHECK(test, capture_has(&capture, "\"message\":\"agentFunctionResponse needs either value or error\""));
    CHECK(test, capture_has(&capture, "\"message\":\"error needs a code and a message string\""));
    CHECK_EQ_STR(test, harness_describe(&capture), "");
    CHECK_EQ_U64(test, protocol.calls.used, 1);
}

static void malformed_records_are_refused(ctest_t *test) {
    start(CREATE);
    records_program_reset(&writer_program);
    records_program_text(&writer_program, records_op_path, (const uint8_t *)"/a", 2);
    records_program_text(&writer_program, records_op_call, (const uint8_t *)"ask", 3);
    uint32_t length = agent_call("m1", records_program_finish(&writer_program, program, sizeof program));
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    length = agent_call("", ask_program("ask", "x"));
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    CHECK_EQ_U64(test, protocol.refused, 2);
}

static void activation_gates_declared_functions(ctest_t *test) {
    start(CREATE);
    agent_flags = 0;
    CHECK(test, send_call("u1", "confirm", NULL) > 0);
    CHECK_EQ_STR(test, harness_describe(&capture), "result 7 'u1' 'Function 'confirm' requires user activation'\ncommit 1\n");
    CHECK_EQ_U64(test, protocol.calls.used, 0);
    agent_flags = records_agent_activated;
    CHECK(test, send_call("u2", "confirm", NULL) > 0);
    agent_flags = 0;
    CHECK(test, capture_has(&capture, "\"functionCallId\":\"u2\",\"callFunction\":{\"@call\":\"confirm\""));
    CHECK_EQ_U64(test, protocol.calls.used, 1);
}

static void synced_surfaces_attach_their_model(ctest_t *test) {
    start(SYNCED "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/n\",\"value\":3}}\n");
    CHECK(test, send_call("d1", "ask", "x") > 0);
    static const char expected[] = "{\"message\":{\"version\":\"1.0\",\"callAgentFunction\":{\"surfaceId\":\"s\",\"functionCallId\":\"d1\","
                                   "\"callFunction\":{\"@call\":\"ask\",\"catalogId\":\"agents\",\"args\":{\"q\":\"x\"}}}},"
                                   "\"metadata\":{\"a2uiRendererDataModel\":{\"version\":\"1.0\",\"surfaces\":{\"s\":{\"n\":3}}}}}\n";
    CHECK_EQ_MEM(test, capture.json, capture.json_used, expected, strlen(expected));
}

static uint32_t fill_program(const char *given) {
    records_program_reset(&writer_program);
    records_program_text(&writer_program, records_op_string, (const uint8_t *)"o", 1);
    if (given != NULL) {
        records_program_text(&writer_program, records_op_string, (const uint8_t *)"x", 1);
        records_program_text(&writer_program, records_op_string, (const uint8_t *)given, (uint32_t)strlen(given));
    }
    records_program_emit(&writer_program, records_op_object, given != NULL ? 1 : 0, 0);
    records_program_emit(&writer_program, records_op_object, 1, 0);
    records_program_text(&writer_program, records_op_call, (const uint8_t *)"fill", 4);
    records_program_resolve(&writer_program, RECORDS_NO_CATALOG, RECORDS_NONE);
    return records_program_finish(&writer_program, program, sizeof program);
}

static void schema_defaults_fill_the_arguments(ctest_t *test) {
    static const char *const given[] = {NULL, "y"};
    static const char *const args[] = {"\"args\":{\"o\":{\"x\":false},\"q\":\"d\"}}}}", "\"args\":{\"o\":{\"x\":\"y\"},\"q\":\"d\"}}}}"};
    start(CREATE);
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t length = agent_call(i == 0 ? "f1" : "f2", fill_program(given[i]));
        CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
        harness_drain(&protocol, &capture);
        CHECK(test, capture_has(&capture, args[i]));
    }
}

static void a_call_of_a_deleted_page_is_no_call_of_the_new_one(ctest_t *test) {
    static const char *const told[] = {"result 7 'o1' 'Surface is not active'\ncommit 3\n",
                                       "result 7 'o1' 'Surface is not active'\ncommit 3\nerror - 17\ncommit 4\n"};
    for (uint32_t person = 0; person < 2; person++) {
        start(CREATE);
        uint32_t old = protocol.outbox.sequence - 1;
        harness_run(&protocol, GONE CREATE, 0, &capture);
        harness_reset(&capture);
        agent_seen = old;
        agent_flags = person * records_agent_activated;
        CHECK(test, send_call("o1", "ask", "old") > 0);
        CHECK_EQ_U64(test, capture.json_used + protocol.calls.used, 0);
        CHECK_EQ_STR(test, harness_describe(&capture), told[person]);
        agent_seen = protocol.outbox.sequence - 1;
        CHECK(test, send_call("n1", "ask", "new") > 0);
        CHECK(test, capture_has(&capture, "\"functionCallId\":\"n1\""));
        CHECK_EQ_U64(test, protocol.refused, 0);
    }
    agent_flags = 0;
}

static void a_late_call_that_waits_is_told_when_it_is_offered_again(ctest_t *test) {
    start(CREATE);
    uint32_t old = protocol.outbox.sequence - 1;
    harness_run(&protocol, GONE CREATE, 0, &capture);
    harness_feed(&protocol, (const uint8_t *)HALF, sizeof HALF - 1, &capture);
    harness_reset(&capture);
    agent_seen = old;
    agent_flags = records_agent_activated;
    CHECK_EQ_U64(test, send_call("o1", "ask", "old"), 0);
    CHECK_EQ_U64(test, capture.json_used + capture.records_used + protocol.refused, 0);
    harness_feed(&protocol, (const uint8_t *)HALF_REST, sizeof HALF_REST - 1, &capture);
    harness_reset(&capture);
    CHECK(test, send_call("o1", "ask", "old") > 0);
    agent_flags = 0;
    CHECK_EQ_STR(test, harness_describe(&capture), "result 7 'o1' 'Surface is not active'\ncommit 4\nerror - 17\ncommit 5\n");
}

CTEST_SUITE("agent",
            {"a_late_call_that_waits_is_told_when_it_is_offered_again", a_late_call_that_waits_is_told_when_it_is_offered_again},
            {"a_call_of_a_deleted_page_is_no_call_of_the_new_one", a_call_of_a_deleted_page_is_no_call_of_the_new_one},
            {"calls_reach_the_agent", calls_reach_the_agent},
            {"agent_errors_reach_the_core", agent_errors_reach_the_core},
            {"refusals_answer_the_core", refusals_answer_the_core},
            {"the_pending_table_is_capped", the_pending_table_is_capped},
            {"bad_responses_are_errors", bad_responses_are_errors},
            {"malformed_records_are_refused", malformed_records_are_refused},
            {"activation_gates_declared_functions", activation_gates_declared_functions},
            {"synced_surfaces_attach_their_model", synced_surfaces_attach_their_model},
            {"schema_defaults_fill_the_arguments", schema_defaults_fill_the_arguments})
