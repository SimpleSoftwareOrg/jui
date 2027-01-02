#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;

#define CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"root\",\"component\":\"Button\"}]}}\n"
#define UPDATE "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\","
#define CREATED "hello\ncatalog 0 0 ''\ncreate 0 0 0 's' ''\ncomponent 0 0 0 - 0 'root' 'Button'\ncommit 0\n"

static void run(bool strict, const char *input) {
    harness_open(&protocol, strict, NULL, 0);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static const char window_input[] = CREATE UPDATE
    "\"path\":\"/rows\",\"value\":[{\"name\":\"a\"},\"b\"],\"juiWindow\":{\"offset\":4999,\"length\":100000}}}\n" UPDATE
    "\"path\":\"/rows/5000\",\"value\":\"c\"}}\n" UPDATE "\"path\":\"/rows/5001/x\",\"value\":1}}\n";

static const char window_records[] = CREATED "write 0 '/rows' [] 100000\nwrite 0 '/rows/4999' {}\nwrite 0 '/rows/4999/name' 'a'\n"
                                             "write 0 '/rows/5000' 'b'\ncommit 1\nwrite 0 '/rows/5000' 'c'\ncommit 2\n"
                                             "write 0 '/rows/5001' {}\nwrite 0 '/rows/5001/x' 1\ncommit 3\n";

static void window_declares_then_writes_items(ctest_t *test) {
    static uint8_t out[256];
    static const char model[] = "{\"rows\":[{\"name\":\"a\"},\"c\",{\"x\":1}]}";
    for (uint32_t strict = 0; strict < 2; strict++) {
        run(strict == 1, window_input);
        CHECK_EQ_STR(test, harness_describe(&capture), window_records);
        CHECK_EQ_U64(test, capture.json_used, 0);
    }
    uint32_t length = protocol_data_model(&protocol, 0, out, sizeof out);
    CHECK_EQ_MEM(test, out, length, model, strlen(model));
}

static void new_window_replaces_the_old(ctest_t *test) {
    run(false, CREATE UPDATE "\"path\":\"/rows\",\"value\":[1,2],\"juiWindow\":{\"offset\":70,\"length\":90}}}\n" UPDATE
               "\"path\":\"/rows\",\"value\":[3],\"juiWindow\":{\"length\":2}}}\n" UPDATE "\"value\":[4],\"juiWindow\":{\"offset\":6,\"length\":7}}}\n");
    CHECK_EQ_STR(test, harness_describe(&capture),
                 CREATED "write 0 '/rows' [] 90\nwrite 0 '/rows/70' 1\nwrite 0 '/rows/71' 2\ncommit 1\n"
                         "write 0 '/rows' [] 2\nwrite 0 '/rows/0' 3\ncommit 2\nwrite 0 '' [] 7\nwrite 0 '/6' 4\ncommit 3\n");
    CHECK_EQ_U64(test, capture.json_used, 0);
}

static const char *const window_refusals[][2] = {
    {"\"value\":[],\"juiWindow\":7", "\"/juiWindow\",\"message\":\"juiWindow must be an object\""},
    {"\"value\":[],\"juiWindow\":{\"length\":0}", "\"/juiWindow/length\",\"message\":\"juiWindow length must be a positive integer\""},
    {"\"value\":[],\"juiWindow\":{\"offset\":0}", "\"/juiWindow/length\",\"message\":\"juiWindow length must be a positive integer\""},
    {"\"value\":[],\"juiWindow\":{\"length\":1.5}", "\"/juiWindow/length\",\"message\":\"juiWindow length must be a positive integer\""},
    {"\"value\":[],\"juiWindow\":{\"length\":-3}", "\"/juiWindow/length\",\"message\":\"juiWindow length must be a positive integer\""},
    {"\"value\":[],\"juiWindow\":{\"length\":\"5\"}", "\"/juiWindow/length\",\"message\":\"juiWindow length must be a positive integer\""},
    {"\"value\":[],\"juiWindow\":{\"length\":16777217}", "\"/juiWindow/length\",\"message\":\"juiWindow length exceeds the window cap\""},
    {"\"value\":[],\"juiWindow\":{\"length\":99999999999}", "\"/juiWindow/length\",\"message\":\"juiWindow length exceeds the window cap\""},
    {"\"value\":[],\"juiWindow\":{\"offset\":-1,\"length\":5}", "\"/juiWindow/offset\",\"message\":\"juiWindow offset must be a non-negative integer\""},
    {"\"value\":[],\"juiWindow\":{\"offset\":[1],\"length\":5}", "\"/juiWindow/offset\",\"message\":\"juiWindow offset must be a non-negative integer\""},
    {"\"value\":[1,2],\"juiWindow\":{\"offset\":4,\"length\":5}", "\"/value\",\"message\":\"juiWindow items run past its length\""},
    {"\"value\":[],\"juiWindow\":{\"offset\":6,\"length\":5}", "\"/value\",\"message\":\"juiWindow items run past its length\""},
    {"\"value\":[],\"juiWindow\":{\"offset\":99999999999,\"length\":5}", "\"/value\",\"message\":\"juiWindow items run past its length\""},
    {"\"value\":{\"a\":1},\"juiWindow\":{\"length\":5}", "\"/value\",\"message\":\"juiWindow value must be an array\""},
    {"\"value\":null,\"juiWindow\":{\"length\":5}", "\"/value\",\"message\":\"juiWindow value must be an array\""},
    {"\"juiWindow\":{\"length\":5}", "\"/value\",\"message\":\"value is required\""},
};

static void window_refusals_name_the_field(ctest_t *test) {
    for (uint32_t i = 0; i < sizeof window_refusals / sizeof window_refusals[0]; i++) {
        input_start();
        input_put(CREATE UPDATE "\"path\":\"/r\",");
        input_put(window_refusals[i][0]);
        input_put("}}\n");
        run(false, input_text());
        CHECK(test, capture_has(&capture, "{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":"));
        CHECK(test, capture_has(&capture, window_refusals[i][1]));
        CHECK_EQ_U64(test, protocol.errors, 1);
        CHECK_EQ_STR(test, harness_describe(&capture), CREATED);
    }
}

static void unknown_window_fields_follow_the_mode(ctest_t *test) {
    static const char input[] = CREATE UPDATE "\"path\":\"/r\",\"value\":[],\"juiWindow\":{\"length\":5,\"step\":1}}}\n";
    run(false, input);
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED "write 0 '/r' [] 5\ncommit 1\n");
    run(true, input);
    CHECK(test, capture_has(&capture, "\"path\":\"/juiWindow/step\",\"message\":\"Unknown juiWindow field\""));
    CHECK_EQ_STR(test, harness_describe(&capture), CREATED);
}

static void window_bounds_later_writes(ctest_t *test) {
    static const char *const cases[][2] = {
        {"\"path\":\"/rows/10/x\",\"value\":1", "\"message\":\"List index is before the window\""},
        {"\"path\":\"/rows/100000\",\"value\":1", "\"message\":\"A list index is at most 4095\""},
    };
    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        input_start();
        input_put(window_input);
        input_put(UPDATE);
        input_put(cases[i][0]);
        input_put("}}\n");
        run(false, input_text());
        CHECK(test, capture_has(&capture, "{\"code\":\"DATA_ERROR\",\"surfaceId\":\"s\",\"path\":\"/path\","));
        CHECK(test, capture_has(&capture, cases[i][1]));
        CHECK_EQ_STR(test, harness_describe(&capture), window_records);
    }
}

static uint64_t inbound[512];
static uint8_t payload[512];
static RecordsProgramWriter payload_writer;

static uint32_t action_record(uint64_t digest) {
    records_program_reset(&payload_writer);
    records_program_text(&payload_writer, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&payload_writer, records_op_string, (const uint8_t *)"go", 2);
    records_program_emit(&payload_writer, records_op_object, 1, 0);
    uint32_t length = records_program_finish(&payload_writer, payload, sizeof payload);
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, sizeof inbound, 1);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, 0);
    action->surface = 0;
    action->component = 0;
    action->digest = digest;
    action->payload = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    return writer.used;
}

static const char action_head[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"go\",\"surfaceId\":\"s\",\"sourceComponentId\":\"root\","
                                  "\"timestamp\":\"1970-01-01T00:00:00.000Z\",\"context\":{}";

static void action_digest_goes_to_metadata(ctest_t *test) {
    static const uint64_t digests[] = {0, 0x0123456789abcdefull, 0xffull};
    static const char *const endings[] = {"}}\n", ",\"metadata\":{\"extensions\":{\"org_simplesoftware_jui_digest\":\"0123456789abcdef\"}}}}\n",
                                          ",\"metadata\":{\"extensions\":{\"org_simplesoftware_jui_digest\":\"00000000000000ff\"}}}}\n"};
    run(false, CREATE);
    input_start();
    for (uint32_t i = 0; i < sizeof digests / sizeof digests[0]; i++) {
        uint32_t length = action_record(digests[i]);
        CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
        input_put(action_head);
        input_put(endings[i]);
    }
    harness_drain(&protocol, &capture);
    CHECK_EQ_MEM(test, capture.json, capture.json_used, input_text(), input_length());
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static const char host_extensions[] = " {\"extensions\": {\"com_example\": [1, {\"a\": null}], \"b\": \"x\"}}\n";

static void host_metadata_joins_the_digest(ctest_t *test) {
    static const uint64_t digests[] = {0xffull, 0, 0};
    static const uint32_t causes[] = {0, 0, 5};
    static const char *const endings[] = {(",\"metadata\":{\"extensions\":{\"org_simplesoftware_jui_digest\":\"00000000000000ff\","
                                           "\"com_example\":[1,{\"a\":null}],\"b\":\"x\"}}}}\n"),
                                          ",\"metadata\":{\"extensions\":{\"com_example\":[1,{\"a\":null}],\"b\":\"x\"}}}}\n", "}}\n"};
    run(false, CREATE);
    input_start();
    for (uint32_t i = 0; i < sizeof digests / sizeof digests[0]; i++) {
        uint32_t held = protocol_action_metadata(&protocol, causes[i], (const uint8_t *)host_extensions, sizeof host_extensions - 1);
        CHECK_EQ_U64(test, held, 0);
        uint32_t length = action_record(digests[i]);
        CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
        input_put(action_head);
        input_put(endings[i]);
    }
    harness_drain(&protocol, &capture);
    CHECK_EQ_MEM(test, capture.json, capture.json_used, input_text(), input_length());
}

static void host_metadata_refusals(ctest_t *test) {
    static const char *const refused[] = {"{\"extensions\":{\"com-example\":1}}", "{\"extensions\":{\"org_simplesoftware_jui_digest\":1}}",
                                          "{\"extensions\":{\"org_simplesoftware_jui_press\":1}}",
                                          "{\"other\":{}}", "{\"extensions\":[]}", "{\"extensions\":{}} x", "[]", "{\"extensions\":{\"a\":}",
                                          "{\"extensions\":{},\"extensions\":{}}", "{\"extensions\":{\"a\":1}"};
    static uint8_t long_text[protocol_action_metadata_cap + 64];
    run(false, CREATE);
    for (uint32_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        uint32_t code = protocol_action_metadata(&protocol, 0, (const uint8_t *)refused[i], (uint32_t)strlen(refused[i]));
        CHECK_EQ_U64(test, code, records_code_validation_failed);
    }
    memset(long_text, 'a', sizeof long_text);
    memcpy(long_text, "{\"extensions\":{\"a\":\"", 20);
    memcpy(long_text + sizeof long_text - 4, "\"}}\n", 4);
    CHECK_EQ_U64(test, protocol_action_metadata(&protocol, 0, long_text, sizeof long_text), records_code_validation_failed);
    CHECK_EQ_U64(test, protocol_action_metadata(&protocol, 0, (const uint8_t *)"{}", 2), 0);
    CHECK(test, !protocol.action_metadata.held || protocol.action_metadata.length == 0);
}

CTEST_SUITE("window",
            {"window_declares_then_writes_items", window_declares_then_writes_items},
            {"new_window_replaces_the_old", new_window_replaces_the_old},
            {"window_refusals_name_the_field", window_refusals_name_the_field},
            {"unknown_window_fields_follow_the_mode", unknown_window_fields_follow_the_mode},
            {"window_bounds_later_writes", window_bounds_later_writes},
            {"action_digest_goes_to_metadata", action_digest_goes_to_metadata},
            {"host_metadata_joins_the_digest", host_metadata_joins_the_digest},
            {"host_metadata_refusals", host_metadata_refusals})
