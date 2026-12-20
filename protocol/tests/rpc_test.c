#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;
static Capture other;
static uint64_t inbound[256];
static uint8_t program[512];
static RecordsProgramWriter writer_program;

static const char open_strings[] = "Text\000Column\000text";
static const CatalogType open_types[] = {{0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {5, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const ProtocolCatalog open = {"open", "1.0", open_strings, NULL, open_types, NULL, NULL, 2, 0, catalog_open_functions, NULL, 0,
                                     "{\"catalogId\":\"open\"}", NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const open_list[] = {&open};

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define CALL "{\"version\":\"1.0\",\"callRendererFunction\":{"
#define SUM "\"callFunction\":{\"@call\":\"sum\",\"args\":{\"a\":1,\"b\":{\"@path\":\"/n\"}},\"catalogId\":\"open\"}"

static void run_open(bool strict, const char *input) {
    harness_open(&protocol, strict, open_list, 1);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static void run_default(const char *input) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, true, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static void calls_become_records(ctest_t *test) {
    run_open(true, CALL "\"functionCallId\":\"c1\"," SUM "}}\n"
                   "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"open\"}}\n"
                   CALL "\"surfaceId\":\"s\"," SUM ",\"functionCallId\":\"c2\"}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "call - 'c1' [ s:a n:1 s:b path:/n object:2 call:sum/1 ]\ncommit 0\n") != NULL);
    CHECK(test, strstr(harness_describe(&capture), "call 0 'c2' [ s:a n:1 s:b path:/n object:2 call:sum/1 ]\ncommit 2\n") != NULL);
}

static void refused_calls_are_answered(ctest_t *test) {
    run_default(CALL "\"functionCallId\":\"c1\",\"callFunction\":{\"@call\":\"formatString\",\"args\":{\"value\":\"x\"},"
                     "\"catalogId\":\"" BASIC "\"}}}\n");
    CHECK(test, capture_has(&capture, "{\"version\":\"1.0\",\"rendererFunctionResponse\":{\"functionCallId\":\"c1\",\"error\":"
                                      "{\"code\":\"INVALID_FUNCTION_CALL\",\"message\":\"rendererOnly function called by the agent\"}}}\n"));
    run_open(true, CALL "\"functionCallId\":\"c2\",\"surfaceId\":\"gone\"," SUM "}}\n");
    CHECK(test, capture_has(&capture, "\"functionCallId\":\"c2\",\"error\":{\"code\":\"INVALID_FUNCTION_CALL\",\"message\":\"Surface is not active\"}"));
    run_open(true, CALL "\"functionCallId\":\"c3\",\"callFunction\":{\"@call\":\"@index\",\"catalogId\":\"open\"}}}\n");
    CHECK(test, capture_has(&capture, "\"functionCallId\":\"c3\",\"error\":{\"code\":\"EXECUTION_ERROR\""));
    CHECK_EQ_STR(test, harness_describe(&capture), "hello\n");
}

static void malformed_calls_are_errors(ctest_t *test) {
    run_open(true, CALL SUM "}}\n");
    CHECK(test, capture_has(&capture, "{\"version\":\"1.0\",\"error\":{\"code\":\"INVALID_FUNCTION_CALL\",\"surfaceId\":\"\","
                                      "\"path\":\"/functionCallId\",\"message\":\"functionCallId is required\"}}\n"));
    run_open(true, CALL "\"callFunction\":{\"@call\":\"sum\"},\"functionCallId\":\"c4\"}}\n");
    CHECK(test, capture_has(&capture, "{\"version\":\"1.0\",\"error\":{\"code\":\"INVALID_FUNCTION_CALL\",\"functionCallId\":\"c4\","));
    CHECK(test, capture_has(&capture, "\"message\":\"callFunction requires catalogId\"}}\n"));
    run_open(true, CALL "\"functionCallId\":\"c5\",\"callFunction\":7}}\n");
    CHECK(test, capture_has(&capture, "\"functionCallId\":\"c5\",\"path\":\"/callFunction\",\"message\":\"callFunction must be an object\""));
    CHECK_EQ_U64(test, protocol.errors, 1);
}

static uint32_t result_records(uint32_t code, uint32_t value_length) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, sizeof inbound, 1);
    RecordsFunctionResult *result = records_writer_start(&writer, records_kind_function_result, 0);
    if (result != NULL) {
        result->code = code;
        result->call_id = records_writer_tail(&writer, "c\"1", 3);
        result->value = records_writer_tail(&writer, program, value_length);
        result->message = records_writer_tail(&writer, "no", 2);
    }
    records_writer_finish(&writer);
    return writer.used;
}

static uint32_t constant_program(void) {
    records_program_reset(&writer_program);
    records_program_text(&writer_program, records_op_string, (const uint8_t *)"ok", 2);
    records_program_emit(&writer_program, records_op_true, 0, 0);
    records_program_emit(&writer_program, records_op_list, 2, 0);
    return records_program_finish(&writer_program, program, sizeof program);
}

static void results_become_responses(ctest_t *test) {
    run_open(true, "");
    uint32_t length = result_records(0, constant_program());
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    length = result_records(records_code_execution_error, 0);
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    harness_drain(&protocol, &capture);
    static const char expected[] = "{\"version\":\"1.0\",\"rendererFunctionResponse\":{\"functionCallId\":\"c\\\"1\",\"value\":[\"ok\",true]}}\n"
                                   "{\"version\":\"1.0\",\"rendererFunctionResponse\":{\"functionCallId\":\"c\\\"1\",\"error\":"
                                   "{\"code\":\"EXECUTION_ERROR\",\"message\":\"no\"}}}\n";
    CHECK_EQ_MEM(test, capture.json, capture.json_used, expected, strlen(expected));
    length = result_records(records_code_count, 0);
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    length = result_records(0, 0);
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    CHECK_EQ_U64(test, protocol.refused, 2);
}

static void batches_hold_messages(ctest_t *test) {
    run_open(false, "[{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"a\",\"catalogId\":\"open\"}},7,"
                    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"b\",\"catalogId\":\"open\"}}]\n"
                    "{\"messages\":[{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"a\"}},[1,{}],"
                    CALL "\"functionCallId\":\"c6\"," SUM "}}]}\n{\"messages\":5}\n");
    CHECK_EQ_STR(test, harness_describe(&capture), "hello\ncatalog 0 2 'open'\ncreate 0 0 0 'a' 'open'\ncommit 0\n"
                                                   "create 1 0 0 'b' 'open'\ncommit 1\ndelete 0\ncommit 2\n"
                                                   "call - 'c6' [ s:a n:1 s:b path:/n object:2 call:sum/1 ]\ncommit 3\n");
    CHECK(test, capture_has(&capture, "\"message\":\"A message must be a JSON object\""));
    CHECK(test, capture_has(&capture, "\"message\":\"messages must be an array of messages\""));
    CHECK_EQ_U64(test, protocol.errors, 3);
}

static void feed_in_pieces(const uint8_t *bytes, uint32_t length, uint32_t piece, Capture *into) {
    harness_open(&protocol, false, open_list, 1);
    harness_reset(into);
    for (uint32_t done = 0; done < length; done += piece) {
        harness_feed(&protocol, bytes + done, length - done < piece ? length - done : piece, into);
    }
    harness_finish(&protocol, into);
}

static bool pieces_agree(const char *input, uint32_t length) {
    const uint8_t *bytes = (const uint8_t *)input;
    bool agree = true;
    for (uint32_t piece = 1; piece < 8; piece++) {
        feed_in_pieces(bytes, length, piece, &other);
        feed_in_pieces(bytes, length, length, &capture);
        agree = agree && capture.records_used == other.records_used && capture.json_used == other.json_used &&
                memcmp(capture.records, other.records, capture.records_used) == 0 && memcmp(capture.json, other.json, capture.json_used) == 0;
    }
    return agree;
}

static void chunks_never_split_a_batch(ctest_t *test) {
    static const char reproducer[] = {'[', 0};
    CHECK(test, pieces_agree(reproducer, sizeof reproducer));
    CHECK(test, capture_has(&capture, "\"message\":\"Malformed JSON or a string over the string cap\""));
    static const char deferred[] = "[" CALL "\"callFunction\":7,\"functionCallId\":\"c8\"}}]\n" CALL "\"callFunction\":7,\"functionCallId\":\"c9\"}}\n";
    CHECK(test, pieces_agree(deferred, (uint32_t)strlen(deferred)));
    CHECK(test, capture_has(&capture, "\"functionCallId\":\"c8\""));
    CHECK(test, capture_has(&capture, "\"functionCallId\":\"c9\""));
}

static void surface_metadata_is_a_record(ctest_t *test) {
    run_open(true, "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"m\",\"catalogId\":\"open\","
                   "\"metadata\":{\"extensions\":{\"trace\":\"t1\"}}}}\n");
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "metadata 0 [ s:extensions s:trace s:t1 object:1 object:1 ]\n") != NULL);
}

static void allowances_relax_the_topology(ctest_t *test) {
    static const char orphan[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"o\",\"catalogId\":\"open\",\"components\":["
                                 "{\"id\":\"root\",\"component\":\"Text\"},{\"id\":\"lost\",\"component\":\"Text\"}]}}\n";
    run_open(true, orphan);
    CHECK_EQ_U64(test, protocol.errors, 1);
    harness_open(&protocol, true, open_list, 1);
    protocol.allowed = protocol_allow_orphans;
    harness_reset(&capture);
    harness_run(&protocol, orphan, 0, &capture);
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void inline_catalogs_are_announced(ctest_t *test) {
    static uint8_t line[2048];
    ProtocolConfig config = {false, open_list, 1};
    uint32_t length = protocol_capabilities(&config, line, sizeof line);
    static const char expected[] = "{\"1.0\":{\"supportedCatalogIds\":[\"open\"],\"inlineCatalogs\":[{\"catalogId\":\"open\"}]},";
    CHECK(test, length > strlen(expected));
    CHECK_EQ_MEM(test, line, strlen(expected), expected, strlen(expected));
}

CTEST_SUITE("rpc",
            {"calls_become_records", calls_become_records},
            {"refused_calls_are_answered", refused_calls_are_answered},
            {"malformed_calls_are_errors", malformed_calls_are_errors},
            {"results_become_responses", results_become_responses},
            {"batches_hold_messages", batches_hold_messages},
            {"chunks_never_split_a_batch", chunks_never_split_a_batch},
            {"surface_metadata_is_a_record", surface_metadata_is_a_record},
            {"allowances_relax_the_topology", allowances_relax_the_topology},
            {"inline_catalogs_are_announced", inline_catalogs_are_announced})
