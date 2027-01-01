#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;
static Capture other;

static const char basic_strings[] = "Text\000Button\000Column\000text";
static const CatalogType basic_types[] = {{0, catalog_type_declared, 0, 1, 0, 0, 0, 0, 0, 0}, {5, 0, 0, 0, 0, 0, 0, 0, 0, 0}, {12, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const CatalogProperty basic_properties[] = {{19, catalog_kind_any, catalog_property_required, 0, 0, 0}};
static const ProtocolCatalog basic = {"basic", "1.0", basic_strings, NULL, basic_types, basic_properties, NULL, 3, 0, catalog_open_functions,
                                      NULL, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const basic_list[] = {&basic};

static const char create_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"catalogId\":\"basic\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"title\"]},"
    "{\"id\":\"title\",\"component\":\"Text\",\"text\":\"Hi\",\"n\":2,\"b\":true,\"z\":null}]}}\n";
static void run(bool strict, const char *input, Capture *into) {
    harness_open(&protocol, strict, NULL, 0);
    harness_reset(into);
    harness_run(&protocol, input, 0, into);
}

static void expect(ctest_t *test, const char *input, const char *records, const char *json) {
    run(false, input, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture), records);
    CHECK_EQ_MEM(test, capture.json, capture.json_used, json, strlen(json));
}

static void expect_json(ctest_t *test, bool strict, const char *input, const char *json) {
    run(strict, input, &capture);
    CHECK_EQ_MEM(test, capture.json, capture.json_used, json, strlen(json));
}

static void create_surface_records(ctest_t *test) {
    expect(test, create_input,
           "hello\ncatalog 0 0 'basic'\ncreate 0 0 0 'main' 'basic'\ncomponent 0 0 0 - 0 'root' 'Column'\n"
           "children 0 0 'children' list 1\ncomponent 0 1 0 - 4 'title' 'Text'\nproperty 0 1 'text' 'Hi'\n"
           "property 0 1 'n' 2\nproperty 0 1 'b' true\nproperty 0 1 'z' null\ncommit 0\n",
           "");
}

static void catalogs_fill_types(ctest_t *test) {
    harness_open(&protocol, false, basic_list, 1);
    harness_reset(&capture);
    harness_run(&protocol, create_input, 0, &capture);
    CHECK_EQ_STR(test, harness_describe(&capture),
                 "hello\ncatalog 0 3 'basic'\ncreate 0 0 0 'main' 'basic'\ncomponent 0 0 0 2 0 'root' 'Column'\n"
                 "children 0 0 'children' list 1\ncomponent 0 1 0 0 4 'title' 'Text'\nproperty 0 1 'text'#0 'Hi'\n"
                 "property 0 1 'n' 2\nproperty 0 1 'b' true\nproperty 0 1 'z' null\ncommit 0\n");
    CHECK_EQ_U64(test, protocol.errors, 1);
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void surface_id_may_come_last(ctest_t *test) {
    expect(test,
           "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"a\",\"component\":\"Row\","
           "\"children\":[\"b\"]}]}}\n"
           "{\"version\":\"1.0\",\"updateComponents\":{\"components\":[{\"id\":\"b\",\"component\":\"Text\",\"text\":\"hi\"},"
           "{\"id\":\"a\",\"component\":\"Row\",\"child\":\"c\"}],\"surfaceId\":\"s\"}}\n",
           "hello\ncatalog 0 0 ''\ncreate 0 0 0 's' ''\ncomponent 0 0 0 - 0 'a' 'Row'\nchildren 0 0 'children' list 1\n"
           "commit 0\ncomponent 0 1 0 - 1 'b' 'Text'\nproperty 0 1 'text' 'hi'\ncomponent 0 0 0 - 0 'a' 'Row'\n"
           "children 0 0 'child' list 4\ncommit 1\n",
           "");
}

static void failed_messages_leave_nothing(ctest_t *test) {
    expect(test,
           "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\"}}\n"
           "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"y\",\"component\":\"T\"},"
           "{\"id\":\"z\",\"component\":\"T\",\"child\":\"w\"},{\"id\":\"z\",\"component\":\"T\"}]}}\n"
           "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"q\",\"component\":\"T\"}]}}\n",
           "hello\ncatalog 0 0 ''\ncreate 0 0 0 's' ''\ncommit 0\ncomponent 0 0 0 - 0 'q' 'T'\ncommit 1\n",
           "{\"version\":\"1.0\",\"error\":{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"s\",\"path\":\"/components/2/id\","
           "\"message\":\"z (T): Duplicate component id in one message\"}}\n");
}

static void values_compile_to_programs(ctest_t *test) {
    expect(test,
           "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"a\",\"component\":\"T\","
           "\"l\":[1,\"x\",[true]],\"o\":{\"k\":{\"@path\":\"p\"},\"j\":{\"@call\":\"f\",\"catalogId\":\"lib\",\"args\":"
           "{\"v\":{\"@path\":\"/q\"}}}},\"i\":{\"@call\":\"@index\"},\"action\":{\"event\":{\"name\":\"go\"}}}]}}\n",
           "hello\ncatalog 0 0 'lib'\ncatalog 1 0 ''\ncreate 0 1 0 's' ''\ncomponent 0 0 1 - 4 'a' 'T'\n"
           "property 0 0 'l' [ n:1 s:x true list:1 list:3 ]\n"
           "property 0 0 'o' [ s:k path:p s:j s:v path:/q object:1 call:f/1 object:2 ]\n"
           "property 0 0 'i' [ n:0 index ]\nproperty 0 0 'action' [ s:name s:go object:1 ] action event\n"
           "commit 0\n",
           "");
}

static const char data_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"dataModel\":{\"name\":\"Ada\",\"l\":[1,{\"a~b/c\":true}]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a/b/2\",\"value\":{\"x\":1}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a/b/0\",\"value\":null}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a/b\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/a/b\",\"value\":null}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/missing/x\",\"value\":null}}\n";

static void data_model_flattens(ctest_t *test) {
    expect(test, data_input,
           "hello\ncatalog 0 0 ''\ncreate 0 0 0 's' ''\nwrite 0 '' {}\nwrite 0 '/name' 'Ada'\nwrite 0 '/l' []\n"
           "write 0 '/l/0' 1\nwrite 0 '/l/1' {}\nwrite 0 '/l/1/a~0b~1c' true\ncommit 0\n"
           "write 0 '/a' {}\nwrite 0 '/a/b' []\nwrite 0 '/a/b/0' null\nwrite 0 '/a/b/1' null\nwrite 0 '/a/b/2' {}\n"
           "write 0 '/a/b/2/x' 1\ncommit 1\nwrite 0 '/a/b/0' null\ncommit 2\nremove 0 '/a/b'\ncommit 3\ncommit 4\n",
           "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/value\","
           "\"message\":\"value is required\"}}\n");
}

static void data_model_serialises(ctest_t *test) {
    static uint8_t out[256];
    static const char expected[] = "{\"name\":\"Ada\",\"l\":[1,{\"a~b/c\":true}],\"a\":{}}";
    run(false, data_input, &capture);
    uint32_t length = protocol_data_model(&protocol, 0, out, sizeof out);
    CHECK_EQ_MEM(test, out, length, expected, strlen(expected));
    CHECK_EQ_U64(test, protocol_data_model(&protocol, 0, out, 8), 0);
    CHECK_EQ_U64(test, protocol_data_model(&protocol, 5, out, sizeof out), 0);
}

static void root_writes_and_deletes(ctest_t *test) {
    expect(test,
           "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\"}}\n"
           "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"value\":[true]}}\n"
           "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/\",\"value\":null}}\n"
           "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s\",\"path\":\"/0/x\",\"value\":1.5}}\n"
           "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n"
           "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s\"}}\n",
           "hello\ncatalog 0 0 ''\ncreate 0 0 0 's' ''\ncommit 0\nwrite 0 '' []\nwrite 0 '/0' true\ncommit 1\n"
           "write 0 '' {}\ncommit 2\nwrite 0 '/0' {}\nwrite 0 '/0/x' 1.5\ncommit 3\ndelete 0\ncommit 4\ncommit 5\n",
           "");
}

static void envelope_errors(ctest_t *test) {
    expect_json(test, false,
                "[1]\n{\"version\":\"1.0\"}\n{\"createSurface\":{\"surfaceId\":\"q\"}}\n"
                "{\"version\":\"2.0\",\"deleteSurface\":{\"surfaceId\":\"q\"}}\nnot json\n"
                "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"nope\",\"components\":[]}}\n",
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":\"\",\"message\":\"A message must be a JSON object\"}}\n"
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":\"\",\"message\":\"Message has no message kind\"}}\n"
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"q\",\"path\":\"\","
                "\"message\":\"Missing required version field; it is \\\"1.0\\\"\"}}\n"
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"q\",\"path\":\"\","
                "\"message\":\"Unsupported protocol version; send \\\"1.0\\\"\"}}\n"
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":\"\","
                "\"message\":\"Malformed JSON\"}}\n"
                "{\"version\":\"1.0\",\"error\":{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"nope\",\"path\":\"/surfaceId\","
                "\"message\":\"Surface is not active; send createSurface first\"}}\n");
}

static void strict_mode_refuses_unknown(ctest_t *test) {
    static const char input[] =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"extra\":1}}\n"
        "{\"version\":\"1.0\",\"bogus\":1,\"createSurface\":{\"surfaceId\":\"t\"}}\n"
        "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"p\",\"component\":\"T\","
        "\"v\":{\"@path\":\"/a\",\"x\":1}}]}}\n";
    expect_json(test, true, input,
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/extra\","
                "\"message\":\"Unknown message field\"}}\n"
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":\"/bogus\",\"message\":\"Unknown message key\"}}\n"
                "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"s\",\"path\":\"/components/0/v/x\","
                "\"message\":\"p (T): Unknown member in a binding or call\"}}\n");
    run(false, input, &other);
    CHECK_EQ_U64(test, other.json_used, 0);
}

static void start_built(void) {
    input_start();
    input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\"}}\n");
}

static const char mixed_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"catalogId\":\"basic\",\"sendDataModel\":true,"
    "\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"title\",\"go\"]},{\"id\":\"title\","
    "\"component\":\"Text\",\"text\":{\"@path\":\"/name\"},\"size\":2.5e1},{\"id\":\"go\",\"component\":\"Button\","
    "\"child\":\"title\",\"action\":{\"event\":{\"name\":\"press\",\"context\":{\"who\":{\"@path\":\"/name\"}}}}}],"
    "\"dataModel\":{\"name\":\"Ad\\u00e9 \\ud83d\\ude00\",\"list\":[1,{\"a~b/c\":true}]}}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/list/4\",\"value\":\"x\"}}\n"
    "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"main\",\"path\":\"/name\"}}\n  \n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"components\":[{\"id\":\"t2\",\"component\":\"Text\",\"text\":{\"@call\":"
    "\"formatString\",\"args\":{\"value\":\"${/name}\"}},\"n\":{\"@call\":\"@index\",\"args\":{\"offset\":1}}},{\"id\":\"l\","
    "\"component\":\"Column\",\"children\":{\"componentId\":\"t2\",\"path\":\"/list\"}}],\"surfaceId\":\"main\"}}\n"
    "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"main\"}}\nnot json\n{\"version\":\"1.0\",\"x\":tru}\n"
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"x\",\"components\":[{\"id\":\"a\"}]}}\n12";

static bool same_capture(const Capture *left, const Capture *right) {
    return left->records_used == right->records_used && left->json_used == right->json_used &&
           memcmp(left->records, right->records, left->records_used) == 0 && memcmp(left->json, right->json, left->json_used) == 0;
}

static void run_split(const char *input, uint32_t split, Capture *into) {
    uint32_t length = (uint32_t)strlen(input);
    harness_open(&protocol, false, NULL, 0);
    harness_reset(into);
    harness_feed(&protocol, (const uint8_t *)input, split, into);
    harness_feed(&protocol, (const uint8_t *)input + split, length - split, into);
    harness_finish(&protocol, into);
}

static void chunks_never_matter(ctest_t *test) {
    uint32_t length = (uint32_t)strlen(mixed_input);
    run(false, mixed_input, &capture);
    CHECK(test, capture.records_used > 0 && capture.json_used > 0);
    for (uint32_t split = 0; split <= length; split++) {
        run_split(mixed_input, split, &other);
        CHECK(test, same_capture(&capture, &other));
    }
    for (uint32_t piece = 1; piece < 5; piece++) {
        harness_open(&protocol, false, NULL, 0);
        harness_reset(&other);
        harness_run(&protocol, mixed_input, piece, &other);
        CHECK(test, same_capture(&capture, &other));
    }
}

static void backpressure_keeps_records(ctest_t *test) {
    start_built();
    for (uint32_t i = 0; i < 300; i++) {
        input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"p\",\"component\":\"T\",\"t\":\"");
        input_repeat("long text ", 20);
        input_put("\"}]}}\n{\"version\":\"1.0\",\"oops\n");
    }
    run(false, input_text(), &capture);
    harness_open(&protocol, false, NULL, 0);
    harness_reset(&other);
    harness_lazy(&protocol, (const uint8_t *)input_text(), input_length(), &other);
    harness_finish(&protocol, &other);
    CHECK(test, other.short_feeds > 2);
    CHECK(test, !other.stalled);
    CHECK(test, same_capture(&capture, &other));
    CHECK_EQ_U64(test, protocol.errors, 300);
    CHECK_EQ_U64(test, capture.json_used, 300 * strlen("{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":"
                                                       "\"/version\",\"message\":\"Malformed JSON\"}}\n"));
}

static uint64_t inbound[4096];
static uint8_t payload[4096];
static RecordsProgramWriter payload_writer;

static void push_text(uint32_t code, const char *text) {
    records_program_text(&payload_writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

static uint32_t action_payload(const double *numbers, uint32_t count) {
    records_program_reset(&payload_writer);
    push_text(records_op_string, "name");
    push_text(records_op_string, "pr\"ess");
    push_text(records_op_string, "context");
    for (uint32_t i = 0; i < count; i++) {
        push_text(records_op_string, i % 2 == 0 ? "a" : "b\n");
        records_program_number(&payload_writer, numbers[i]);
    }
    push_text(records_op_string, "l");
    records_program_emit(&payload_writer, records_op_true, 0, 0);
    records_program_emit(&payload_writer, records_op_null, 0, 0);
    records_program_emit(&payload_writer, records_op_list, 2, 0);
    records_program_emit(&payload_writer, records_op_object, count + 1, 0);
    push_text(records_op_string, "userMessage");
    push_text(records_op_string, "hi");
    records_program_emit(&payload_writer, records_op_object, 3, 0);
    return records_program_finish(&payload_writer, payload, sizeof payload);
}

static uint32_t inbound_records(uint32_t length, uint64_t time, uint32_t component) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, sizeof inbound, 1);
    RecordsHello *hello = records_writer_start(&writer, records_kind_hello, 0);
    hello->layout_hash = records_layout_hash;
    hello->role = records_role_render;
    (void)records_writer_finish(&writer);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, 0);
    action->surface = 0;
    action->component = component;
    action->time = time;
    action->payload = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    RecordsError *error = records_writer_start(&writer, records_kind_error, 0);
    error->code = records_code_execution_error;
    error->surface = 0;
    error->component = RECORDS_NONE;
    error->path = records_writer_tail(&writer, "/x", 2);
    error->message = records_writer_tail(&writer, "bad \"call\"", 10);
    (void)records_writer_finish(&writer);
    return writer.used;
}

static void actions_become_json(ctest_t *test) {
    static double numbers[] = {0.1, -0.0, 1e300, 0, 123456789012.0, 9.5e18, 2.5, -0.0000001};
    uint64_t smallest = 1;
    memcpy(&numbers[3], &smallest, sizeof smallest);
    run(false, create_input, &capture);
    uint32_t length = inbound_records(action_payload(numbers, 8), 1734567890123, 1);
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    harness_drain(&protocol, &capture);
    static const char expected[] =
        "{\"version\":\"1.0\",\"action\":{\"name\":\"pr\\\"ess\",\"surfaceId\":\"main\",\"sourceComponentId\":\"title\","
        "\"timestamp\":\"2024-12-19T00:24:50.123Z\",\"context\":{\"a\":0.1,\"b\\n\":-0,\"a\":1e300,\"b\\n\":5e-324,"
        "\"a\":123456789012,\"b\\n\":9500000000000000000,\"a\":2.5,\"b\\n\":-1e-7,\"l\":[true,null]},\"userMessage\":\"hi\"}}\n"
        "{\"version\":\"1.0\",\"error\":{\"code\":\"EXECUTION_ERROR\",\"surfaceId\":\"main\",\"path\":\"/x\","
        "\"message\":\"bad \\\"call\\\"\"}}\n";
    CHECK_EQ_MEM(test, capture.json, capture.json_used, expected, strlen(expected));
    CHECK_EQ_U64(test, protocol.refused, 0);
}

static void receive_refuses_bad_records(ctest_t *test) {
    static const double numbers[] = {1.0};
    run(false, create_input, &capture);
    uint32_t length = inbound_records(action_payload(numbers, 1), 0, 7);
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    CHECK_EQ_U64(test, protocol.refused, 1);
    length = inbound_records(action_payload(numbers, 1), 0, 1);
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length - 8), length - 8);
    CHECK_EQ_U64(test, protocol.refused, 2);
    harness_drain(&protocol, &capture);
    CHECK(test, capture_has(&capture, "\"timestamp\":\"1970-01-01T00:00:00.000Z\""));
    CHECK(test, !capture_has(&capture, "EXECUTION_ERROR"));
}

static const char second_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"side\",\"components\":[{\"id\":\"x\",\"component\":\"Text\","
    "\"text\":\"S\"}]}}\n";

static const char partial_input[] = "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"t\"";

static void discard_drops_partial_input(ctest_t *test) {
    run(false, create_input, &capture);
    CHECK(test, protocol_idle(&protocol));
    harness_feed(&protocol, (const uint8_t *)partial_input, (uint32_t)strlen(partial_input), &capture);
    CHECK(test, !protocol_idle(&protocol));
    uint32_t before = capture.records_used;
    protocol_discard(&protocol);
    CHECK(test, protocol_idle(&protocol));
    harness_reset(&other);
    harness_run(&protocol, "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"main\"}}\n", 0, &other);
    CHECK_EQ_STR(test, harness_describe(&other), "delete 0\ncommit 1\n");
    CHECK_EQ_U64(test, capture.records_used, before);
    CHECK_EQ_U64(test, other.json_used, 0);
}

static void close_surfaces_starts_a_session(ctest_t *test) {
    run(false, create_input, &capture);
    harness_run(&protocol, second_input, 0, &capture);
    harness_feed(&protocol, (const uint8_t *)partial_input, (uint32_t)strlen(partial_input), &capture);
    harness_reset(&other);
    CHECK(test, protocol_close_surfaces(&protocol));
    harness_drain(&protocol, &other);
    CHECK_EQ_STR(test, harness_describe(&other), "delete 0\ndelete 1\ncommit 2\n");
    CHECK(test, protocol_close_surfaces(&protocol));
    harness_reset(&other);
    harness_run(&protocol, create_input, 0, &other);
    CHECK_EQ_MEM(test, harness_describe(&other), 27, "create 0 0 0 'main' 'basic'", 27);
    CHECK_EQ_U64(test, other.json_used, 0);
    CHECK_EQ_U64(test, protocol.errors, 0);
}

static void close_surfaces_waits_for_room(ctest_t *test) {
    start_built();
    for (uint32_t i = 0; i < 300; i++) {
        input_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"p\",\"component\":\"T\",\"t\":\"");
        input_repeat("long text ", 20);
        input_put("\"}]}}\n");
    }
    harness_open(&protocol, false, NULL, 0);
    uint32_t fed = protocol_feed(&protocol, (const uint8_t *)input_text(), input_length());
    CHECK(test, fed < input_length());
    CHECK(test, !protocol_close_surfaces(&protocol));
    uint32_t length = 0;
    (void)protocol_records(&protocol, &length);
    protocol_records_drained(&protocol, length);
    CHECK(test, protocol_close_surfaces(&protocol));
    harness_reset(&other);
    harness_drain(&protocol, &other);
    const char *text = harness_describe(&other);
    CHECK_EQ_MEM(test, text, 16, "delete 0\ncommit ", 16);
    CHECK_EQ_U64(test, other.records_used, 48);
}

static const char topology_input[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\"]},{\"id\":\"a\",\"component\":\"Card\",\"child\":\"root\"}]}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Card\",\"child\":\"root\"}]}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"gone\"]}]}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":[{\"id\":\"a\",\"component\":\"Text\"}]}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"s\",\"components\":["
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":[]},{\"id\":\"b\",\"component\":\"Text\"}]}}\n";

static const char cycle_errors[] =
    "{\"version\":\"1.0\",\"error\":{\"code\":\"RECURSION_LIMIT_EXCEEDED\",\"surfaceId\":\"s\",\"message\":\"Circular reference detected\"}}\n"
    "{\"version\":\"1.0\",\"error\":{\"code\":\"RECURSION_LIMIT_EXCEEDED\",\"surfaceId\":\"s\",\"message\":\"Self-reference detected\"}}\n";

static const char strict_errors[] =
    "{\"version\":\"1.0\",\"error\":{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"s\","
    "\"path\":\"/components/0/children/0\",\"message\":\"root: Dangling reference to a component that does not exist\"}}\n"
    "{\"version\":\"1.0\",\"error\":{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"s\",\"message\":\"Missing root component\"}}\n"
    "{\"version\":\"1.0\",\"error\":{\"code\":\"INTEGRITY_ERROR\",\"surfaceId\":\"s\",\"message\":\"Component is not reachable from root\"}}\n";

static void topology_is_checked(ctest_t *test) {
    run(true, topology_input, &capture);
    CHECK_EQ_U64(test, capture.json_used, strlen(cycle_errors) + strlen(strict_errors));
    CHECK(test, memcmp(capture.json, cycle_errors, strlen(cycle_errors)) == 0);
    CHECK(test, memcmp(capture.json + strlen(cycle_errors), strict_errors, strlen(strict_errors)) == 0);
    expect_json(test, false, topology_input, cycle_errors);
}

static const char *chain(uint32_t cards) {
    input_start();
    input_put("{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"components\":[");
    for (uint32_t depth = 0; depth < cards; depth++) {
        input_put("{\"id\":\"c");
        input_number(depth);
        input_put("\",\"component\":\"Card\",\"child\":\"c");
        input_number(depth + 1);
        input_put("\"},");
    }
    input_put("{\"id\":\"c");
    input_number(cards);
    input_put("\",\"component\":\"Text\"}]}}\n");
    return input_text();
}

static void depth_is_bounded(ctest_t *test) {
    expect_json(test, false, chain(protocol_depth_cap), "");
    expect_json(test, false, chain(protocol_depth_cap + 1),
                "{\"version\":\"1.0\",\"error\":{\"code\":\"RECURSION_LIMIT_EXCEEDED\",\"surfaceId\":\"s\","
                "\"message\":\"Global recursion limit exceeded; it is 50 levels\"}}\n");
}

static const char composed_strings[] = "Column\000Header\000Text";
static const uint16_t composed_names[] = {0, 7};
static const CatalogType composed_types[] = {{0, 0, 0, 0, 0, 0, 1, 1, 0, 0}, {7, 0, 0, 0, 0, 1, 0, 0, 0, 0}, {14, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
static const ProtocolCatalog composed = {"composed", "1.0", composed_strings, composed_names, composed_types, NULL, NULL, 3, 0, catalog_open_functions,
                                         NULL, 0, NULL, NULL, NULL, NULL, NULL, 0};
static const ProtocolCatalog *const composed_list[] = {&composed};

static void composition_is_checked(ctest_t *test) {
    static const char input[] =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"composed\",\"components\":["
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"h\",\"t\"]},{\"id\":\"h\",\"component\":\"Header\"},"
        "{\"id\":\"t\",\"component\":\"Text\"}]}}\n"
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"composed\",\"components\":["
        "{\"id\":\"root\",\"component\":\"Header\"}]}}\n"
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"composed\",\"components\":["
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"h\"]},{\"id\":\"h\",\"component\":\"Header\"}]}}\n";
    harness_open(&protocol, false, composed_list, 1);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
    static const char expected[] =
        "{\"version\":\"1.0\",\"error\":{\"code\":\"UNALLOWED_CHILD\",\"surfaceId\":\"s\",\"path\":\"/components/0/children/1\","
        "\"message\":\"root: Container cannot contain this child\"}}\n"
        "{\"version\":\"1.0\",\"error\":{\"code\":\"UNALLOWED_PARENT\",\"surfaceId\":\"s\",\"path\":\"/components/0\","
        "\"message\":\"root: Component cannot be placed under this parent\"}}\n";
    CHECK_EQ_MEM(test, capture.json, capture.json_used, expected, strlen(expected));
}

static void message_rules(ctest_t *test) {
    static const char input[] =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"u\",\"catalogId\":\"nope\"}}\n"
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"m\",\"catalogId\":\"basic\",\"metadata\":{\"owner\":\"me\"}}}\n"
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"p\",\"catalogId\":\"basic\",\"components\":["
        "{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"@path\":\"/a~2\"}}]}}\n";
    harness_open(&protocol, false, basic_list, 1);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
    CHECK(test, capture_has(&capture, "\"CATALOG_NOT_FOUND\",\"surfaceId\":\"u\",\"path\":\"/catalogId\""));
    CHECK(test, capture_has(&capture, "\"surfaceId\":\"m\",\"path\":\"/metadata\",\"message\":\"metadata only holds an extensions object\""));
    CHECK(test, capture_has(&capture, "\"surfaceId\":\"p\",\"path\":\"/components/0/text"));
    CHECK(test, capture_has(&capture, "\"message\":\"root (Text): Invalid path syntax\""));
    CHECK_EQ_U64(test, protocol.errors, 3);
}

CTEST_SUITE("protocol",
            {"create_surface_records", create_surface_records},
            {"catalogs_fill_types", catalogs_fill_types},
            {"surface_id_may_come_last", surface_id_may_come_last},
            {"failed_messages_leave_nothing", failed_messages_leave_nothing},
            {"values_compile_to_programs", values_compile_to_programs},
            {"data_model_flattens", data_model_flattens},
            {"data_model_serialises", data_model_serialises},
            {"root_writes_and_deletes", root_writes_and_deletes},
            {"envelope_errors", envelope_errors},
            {"strict_mode_refuses_unknown", strict_mode_refuses_unknown},
            {"chunks_never_matter", chunks_never_matter},
            {"backpressure_keeps_records", backpressure_keeps_records},
            {"actions_become_json", actions_become_json},
            {"receive_refuses_bad_records", receive_refuses_bad_records},
            {"discard_drops_partial_input", discard_drops_partial_input},
            {"close_surfaces_starts_a_session", close_surfaces_starts_a_session},
            {"close_surfaces_waits_for_room", close_surfaces_waits_for_room},
            {"topology_is_checked", topology_is_checked},
            {"depth_is_bounded", depth_is_bounded},
            {"composition_is_checked", composition_is_checked},
            {"message_rules", message_rules})
