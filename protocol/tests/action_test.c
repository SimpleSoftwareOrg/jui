#include <string.h>

#include "ctest/ctest.h"
#include "harness.h"
#include "input.h"
#include "protocol/protocol.h"

static Protocol protocol;
static Capture capture;
static uint64_t inbound[2048];

#define BASIC "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"
#define CREATE "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s\",\"catalogId\":\"" BASIC "\","
#define SURFACE CREATE "\"components\":[{\"id\":\"root\",\"component\":\"Button\",\"child\":\"label\","
#define TAIL "},{\"id\":\"label\",\"component\":\"Text\",\"text\":\"Go\"}]}}\n"
#define EVENT "{\"name\":\"go\",\"context\":{\"who\":{\"@path\":\"/name\"},\"n\":2},\"userMessage\":\"Going\"}"

typedef struct {
    const uint8_t *bytes;
    uint32_t length;
    uint32_t flags;
} Found;

static void run_default(bool strict, const char *input) {
    ProtocolConfig config = protocol_config_default();
    harness_open(&protocol, strict, config.catalogs, config.catalog_count);
    harness_reset(&capture);
    harness_run(&protocol, input, 0, &capture);
}

static bool key_is(const RecordsProperty *record, const char *key) {
    const uint8_t *name = records_span_bytes(&record->header, record->key_name);
    return record->key_name.length == strlen(key) && memcmp(name, key, record->key_name.length) == 0;
}

static Found program_of(const char *key) {
    Found found = {NULL, 0, 0};
    const uint8_t *bytes = harness_records(&capture);
    uint32_t length = 0;
    for (uint32_t offset = 0; offset < capture.records_used && found.bytes == NULL; offset += length) {
        length = records_check(bytes + offset, capture.records_used - offset);
        const void *view = bytes + offset;
        const RecordsProperty *record = view;
        if (length == 0) {
            break;
        }
        if (record->header.kind == records_kind_property && record->value == records_value_program && key_is(record, key)) {
            found = (Found){records_span_bytes(&record->header, record->text), record->text.length, record->flags};
        }
    }
    return found;
}

static void events_are_unwrapped(ctest_t *test) {
    run_default(true, SURFACE "\"action\":{\"event\":" EVENT "}" TAIL);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "property 0 0 'action'#2 [ s:name s:go s:context s:who path:/name s:n n:2 object:2 "
                                                   "s:userMessage s:Going object:3 ] action event\n") != NULL);
}

static void unwrapped_events_are_the_plain_object(ctest_t *test) {
    run_default(false, SURFACE "\"action\":{\"event\":" EVENT "},\"plain\":" EVENT TAIL);
    Found action = program_of("action");
    Found plain = program_of("plain");
    CHECK_EQ_U64(test, action.flags, records_property_action | records_property_event);
    CHECK_EQ_U64(test, plain.flags, 0);
    CHECK(test, action.bytes != NULL && plain.bytes != NULL);
    CHECK_EQ_MEM(test, action.bytes, action.length, plain.bytes, plain.length);
    CHECK(test, records_program_check(action.bytes, action.length, false));
}

static void a_second_action_is_unwrapped_too(ctest_t *test) {
    run_default(false, SURFACE "\"action\":{\"event\":" EVENT "},\"queryAction\":{\"event\":" EVENT "}" TAIL);
    Found action = program_of("action");
    Found second = program_of("queryAction");
    CHECK_EQ_U64(test, second.flags, 0);
    CHECK(test, action.bytes != NULL && second.bytes != NULL);
    CHECK_EQ_MEM(test, second.bytes, second.length, action.bytes, action.length);
}

static void function_calls_stay_wrapped(ctest_t *test) {
    run_default(true, SURFACE "\"action\":{\"functionCall\":{\"@call\":\"openUrl\",\"args\":{\"url\":\"https://example.com\"}}}" TAIL);
    CHECK_EQ_U64(test, protocol.errors, 0);
    CHECK(test, strstr(harness_describe(&capture), "'action'#2 [ s:functionCall s:url s:https://example.com object:1 call:openUrl/1.10 "
                                                   "object:1 ] action\n") != NULL);
    CHECK_EQ_U64(test, program_of("action").flags, records_property_action);
}

static void other_shapes_stay_as_written(ctest_t *test) {
    run_default(false, SURFACE "\"action\":{\"event\":{\"@path\":\"/e\"}}" TAIL);
    CHECK(test, strstr(harness_describe(&capture), "'action'#2 [ s:event path:/e object:1 ] action\n") != NULL);
    run_default(false, SURFACE "\"action\":{\"event\":{\"name\":\"a\"},\"extra\":1}" TAIL);
    CHECK_EQ_U64(test, program_of("action").flags, records_property_action);
    run_default(false, SURFACE "\"other\":{\"event\":{\"name\":\"a\"}}" TAIL);
    CHECK_EQ_U64(test, program_of("other").flags, 0);
}

enum { full_text = 4096, full_fields = 3, written_twice = 2 };

static uint32_t inbound_action(const uint8_t *payload, uint32_t length) {
    RecordsWriter writer;
    records_writer_open(&writer, (uint8_t *)inbound, sizeof inbound, 1);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, 0);
    action->component = 0;
    action->payload = records_writer_tail(&writer, payload, length);
    return records_writer_finish(&writer) ? writer.used : 0;
}

static uint32_t full_action(void) {
    static RecordsProgramWriter program;
    static uint8_t payload[sizeof inbound];
    static uint8_t text[full_text];
    static const char *const names[] = {"a", "b", "c"};
    memset(text, '\n', sizeof text);
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program, records_op_string, (const uint8_t *)"go", 2);
    records_program_text(&program, records_op_string, (const uint8_t *)"context", 7);
    for (uint32_t i = 0; i < full_fields; i++) {
        text[0] = (uint8_t)names[i][0];
        records_program_text(&program, records_op_string, (const uint8_t *)names[i], 1);
        records_program_text(&program, records_op_string, text, sizeof text);
    }
    records_program_emit(&program, records_op_object, full_fields, 0);
    records_program_emit(&program, records_op_object, 2, 0);
    return inbound_action(payload, records_program_finish(&program, payload, sizeof payload));
}

static void three_full_texts_of_line_ends_go_out(ctest_t *test) {
    run_default(true, SURFACE "\"action\":{\"event\":" EVENT "}" TAIL);
    uint32_t length = full_action();
    CHECK(test, length > full_fields * full_text);
    CHECK_EQ_U64(test, protocol_receive(&protocol, (const uint8_t *)inbound, length), length);
    CHECK_EQ_U64(test, protocol.refused, 0);
    harness_drain(&protocol, &capture);
    CHECK(test, capture.json_used > full_fields * full_text * written_twice - full_fields);
}

static uint32_t amount_action(double amount) {
    static RecordsProgramWriter program;
    static uint8_t payload[sizeof inbound];
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program, records_op_string, (const uint8_t *)"go", 2);
    records_program_text(&program, records_op_string, (const uint8_t *)"context", 7);
    records_program_text(&program, records_op_string, (const uint8_t *)"amount", 6);
    records_program_number(&program, amount);
    records_program_emit(&program, records_op_object, 1, 0);
    records_program_emit(&program, records_op_object, 2, 0);
    return inbound_action(payload, records_program_finish(&program, payload, sizeof payload));
}

static bool sends(double amount, const char *text) {
    run_default(true, SURFACE "\"action\":{\"event\":" EVENT "}" TAIL);
    uint32_t length = amount_action(amount);
    bool taken = protocol_receive(&protocol, (const uint8_t *)inbound, length) == length;
    harness_drain(&protocol, &capture);
    capture.json[capture.json_used] = 0;
    return taken && strstr((const char *)capture.json, text) != NULL;
}

static void the_largest_amounts_go_out_whole(ctest_t *test) {
    CHECK(test, sends(9007199254740991.0, "\"amount\":9007199254740991}"));
    CHECK(test, sends(-9007199254740991.0, "\"amount\":-9007199254740991}"));
    CHECK(test, sends(3000000100.0, "\"amount\":3000000100}"));
}

CTEST_SUITE("action",
            {"events_are_unwrapped", events_are_unwrapped},
            {"unwrapped_events_are_the_plain_object", unwrapped_events_are_the_plain_object},
            {"a_second_action_is_unwrapped_too", a_second_action_is_unwrapped_too},
            {"function_calls_stay_wrapped", function_calls_stay_wrapped},
            {"other_shapes_stay_as_written", other_shapes_stay_as_written},
            {"three_full_texts_of_line_ends_go_out", three_full_texts_of_line_ends_go_out},
            {"the_largest_amounts_go_out_whole", the_largest_amounts_go_out_whole})
