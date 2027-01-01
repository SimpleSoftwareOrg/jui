#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "platform/web/protocol/glue.h"
#include "records/records.h"

enum { capture_words = 262144, text_cap = 65536, stream_cap = 1048576 };

typedef struct {
    uint64_t words[capture_words];
    uint32_t used;
    char text[text_cap];
    uint32_t text_used;
    uint32_t commits;
} Capture;

static Capture first;
static Capture second;
static char stream[stream_cap];
static uint32_t stream_used;

static const char surface_text[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"main\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\"}}\n";
static const char components_text[] =
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"root\",\"component\":\"Column\","
    "\"children\":[\"title\",\"go\"]},{\"id\":\"title\",\"component\":\"Text\",\"text\":\"Hi\"},{\"id\":\"go\",\"component\":"
    "\"Button\",\"child\":\"title\",\"action\":{\"event\":{\"name\":\"press\"}}}]}}\n";

static uint8_t *capture_bytes(Capture *capture) {
    void *view = capture->words;
    return view;
}

static void capture_reset(Capture *capture) {
    capture->used = 0;
    capture->text_used = 0;
    capture->text[0] = 0;
    capture->commits = 0;
}

static void take_records(Capture *capture, uint32_t length) {
    if (capture->used + length <= sizeof capture->words) {
        memcpy(capture_bytes(capture) + capture->used, proto_outbox_address(), length);
        capture->used += length;
    }
}

static void feed_chunk(Capture *capture, const char *bytes, uint32_t length) {
    memcpy(proto_json_inbox_address(), bytes, length);
    uint32_t ready = proto_feed(length);
    while (ready > 0) {
        take_records(capture, ready);
        ready = proto_feed(0);
    }
}

static void feed_pieces(Capture *capture, const char *text, uint32_t length, const uint32_t *pieces, uint32_t count) {
    uint32_t done = 0;
    for (uint32_t turn = 0; done < length; turn++) {
        uint32_t piece = pieces[turn % count];
        uint32_t size = length - done < piece ? length - done : piece;
        feed_chunk(capture, text + done, size);
        done += size;
    }
}

static void put_text(Capture *capture, const char *text, uint32_t length) {
    if (capture->text_used + length + 1 < sizeof capture->text) {
        memcpy(capture->text + capture->text_used, text, length);
        capture->text_used += length;
        capture->text[capture->text_used] = 0;
    }
}

static void describe_record(Capture *capture, const uint8_t *record) {
    static const char *const names[] = {"?",        "hello", "commit", "catalog", "create",  "delete", "component", "property", "children",
                                        "write",    "erase", "action", "error",   "pointer", "key",    "text",      "viewport", "frame",
                                        "prefs"};
    const void *view = record;
    const RecordsHeader *header = view;
    const char *name = header->kind < sizeof names / sizeof names[0] ? names[header->kind] : "?";
    put_text(capture, name, (uint32_t)strlen(name));
    if (header->kind == records_kind_component) {
        const RecordsComponent *component = view;
        put_text(capture, ":", 1);
        put_text(capture, (const char *)records_span_bytes(header, component->component_id), component->component_id.length);
    }
    capture->commits += header->kind == records_kind_commit ? 1 : 0;
    put_text(capture, " ", 1);
}

static bool describe(Capture *capture) {
    const uint8_t *bytes = capture_bytes(capture);
    for (uint32_t offset = 0; offset < capture->used;) {
        uint32_t length = records_check(bytes + offset, capture->used - offset);
        if (length == 0) {
            return false;
        }
        describe_record(capture, bytes + offset);
        offset += length;
    }
    return true;
}

static void stream_start(void) {
    stream_used = 0;
    stream[0] = 0;
}

static void stream_put(const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    if (stream_used + length < sizeof stream) {
        memcpy(stream + stream_used, text, length + 1);
        stream_used += length;
    }
}

static void stream_number(uint32_t value) {
    char digits[12];
    uint32_t count = 0;
    do {
        digits[10 - count] = (char)('0' + value % 10);
        value /= 10;
        count++;
    } while (value > 0);
    digits[11] = 0;
    stream_put(digits + 11 - count);
}

static void interface_stream(void) {
    stream_start();
    stream_put(surface_text);
    stream_put(components_text);
}

static void odd_chunks_give_the_records(ctest_t *test) {
    static const uint32_t odd[] = {7, 1, 13, 31, 2, 97};
    static const uint32_t whole[] = {glue_json_inbox_bytes};
    interface_stream();
    proto_start();
    capture_reset(&first);
    feed_pieces(&first, stream, stream_used, whole, 1);
    proto_start();
    capture_reset(&second);
    feed_pieces(&second, stream, stream_used, odd, sizeof odd / sizeof odd[0]);
    CHECK(test, describe(&first));
    CHECK(test, describe(&second));
    CHECK_EQ_MEM(test, capture_bytes(&first), first.used, capture_bytes(&second), second.used);
    CHECK_EQ_STR(test, second.text,
                 "hello catalog create commit component:root children component:title property component:go children property commit ");
    CHECK_EQ_U64(test, proto_failures(), 0);
    CHECK_EQ_U64(test, proto_json_take(), 0);
}

static uint32_t component_slot(Capture *capture, const char *ident) {
    const uint8_t *bytes = capture_bytes(capture);
    for (uint32_t offset = 0; offset < capture->used;) {
        const void *view = bytes + offset;
        const RecordsHeader *header = view;
        const RecordsComponent *component = view;
        bool named = header->kind == records_kind_component && component->component_id.length == strlen(ident) &&
                     memcmp(records_span_bytes(header, component->component_id), ident, strlen(ident)) == 0;
        if (named) {
            return component->component;
        }
        offset += header->length;
    }
    return RECORDS_NONE;
}

static uint32_t press_payload(uint8_t *out, uint32_t capacity) {
    static RecordsProgramWriter program;
    records_program_reset(&program);
    records_program_text(&program, records_op_string, (const uint8_t *)"name", 4);
    records_program_text(&program, records_op_string, (const uint8_t *)"press", 5);
    records_program_text(&program, records_op_string, (const uint8_t *)"context", 7);
    records_program_emit(&program, records_op_object, 0, 0);
    records_program_emit(&program, records_op_object, 2, 0);
    return records_program_finish(&program, out, capacity);
}

static uint32_t action_records(uint32_t component) {
    static uint8_t payload[256];
    uint32_t length = press_payload(payload, sizeof payload);
    RecordsWriter writer;
    records_writer_open(&writer, proto_record_inbox_address(), proto_record_inbox_capacity(), 1);
    RecordsHello *hello = records_writer_start(&writer, records_kind_hello, 0);
    hello->layout_hash = records_layout_hash;
    hello->role = records_role_render;
    (void)records_writer_finish(&writer);
    RecordsAction *action = records_writer_start(&writer, records_kind_action, 0);
    action->surface = 0;
    action->component = component;
    action->time = 1734567890123;
    action->payload = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    return writer.used;
}

static void actions_give_json(ctest_t *test) {
    interface_stream();
    proto_start();
    capture_reset(&first);
    feed_pieces(&first, stream, stream_used, (const uint32_t[]){5}, 1);
    uint32_t slot = component_slot(&first, "go");
    CHECK(test, slot != RECORDS_NONE);
    uint32_t length = proto_actions(action_records(slot));
    static const char expected[] = "{\"version\":\"1.0\",\"action\":{\"name\":\"press\",\"surfaceId\":\"main\",\"sourceComponentId\":\"go\","
                                   "\"timestamp\":\"2024-12-19T00:24:50.123Z\",\"context\":{}}}\n";
    CHECK_EQ_MEM(test, proto_json_outbox_address(), length, expected, strlen(expected));
    CHECK_EQ_U64(test, proto_actions(0), 0);
    CHECK_EQ_U64(test, proto_failures(), 0);
    CHECK_EQ_U64(test, proto_actions(glue_record_inbox_bytes + 8), 0);
    CHECK_EQ_U64(test, proto_failures(), 1);
}

static void errors_wait_for_a_take(ctest_t *test) {
    stream_start();
    stream_put("not json\n");
    stream_put(surface_text);
    proto_start();
    capture_reset(&first);
    feed_pieces(&first, stream, stream_used, (const uint32_t[]){3}, 1);
    CHECK_EQ_U64(test, proto_failures(), 1);
    uint32_t length = proto_json_take();
    static const char expected[] = "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"path\":\"\","
                                   "\"message\":\"Malformed JSON\"}}\n";
    CHECK_EQ_MEM(test, proto_json_outbox_address(), length, expected, strlen(expected));
    CHECK_EQ_U64(test, proto_json_take(), 0);
    CHECK(test, describe(&first));
    CHECK_EQ_U64(test, first.commits, 1);
}

static void untaken_errors_never_block_input(ctest_t *test) {
    stream_start();
    for (uint32_t i = 0; i < 2000; i++) {
        stream_put("[1]\n");
    }
    stream_put(surface_text);
    proto_start();
    capture_reset(&first);
    feed_pieces(&first, stream, stream_used, (const uint32_t[]){glue_json_inbox_bytes}, 1);
    CHECK(test, describe(&first));
    CHECK_EQ_U64(test, first.commits, 1);
    CHECK_EQ_U64(test, proto_failures(), 2000);
}

static void many_components_stream(uint32_t messages) {
    stream_start();
    stream_put(surface_text);
    for (uint32_t message = 0; message < messages; message++) {
        stream_put("{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[");
        for (uint32_t i = 0; i < 50; i++) {
            stream_put(i == 0 ? "{\"id\":\"c" : ",{\"id\":\"c");
            stream_number(i);
            stream_put("\",\"component\":\"Divider\"}");
        }
        stream_put("]}}\n");
    }
}

static void backpressure_loses_nothing(ctest_t *test) {
    many_components_stream(400);
    proto_start();
    capture_reset(&first);
    feed_pieces(&first, stream, stream_used, (const uint32_t[]){glue_json_inbox_bytes}, 1);
    CHECK(test, describe(&first));
    CHECK_EQ_U64(test, first.commits, 401);
    CHECK_EQ_U64(test, proto_failures(), 0);
}

static void refusal_when_never_drained(ctest_t *test) {
    many_components_stream(400);
    proto_start();
    uint32_t refusals = 0;
    for (uint32_t done = 0; done < stream_used && refusals == 0; done += glue_json_inbox_bytes) {
        uint32_t size = stream_used - done < glue_json_inbox_bytes ? stream_used - done : glue_json_inbox_bytes;
        memcpy(proto_json_inbox_address(), stream + done, size);
        uint32_t before = proto_failures();
        (void)proto_feed(size);
        refusals += proto_failures() - before;
    }
    CHECK_EQ_U64(test, refusals, 1);
    CHECK_EQ_U64(test, proto_feed(glue_json_inbox_bytes + 1), 0);
    CHECK_EQ_U64(test, proto_failures(), 2);
}

static void feed_text(Capture *capture, const char *text) {
    feed_pieces(capture, text, (uint32_t)strlen(text), (const uint32_t[]){glue_json_inbox_bytes}, 1);
}

static void restart_deletes_the_open_surfaces(ctest_t *test) {
    proto_start();
    capture_reset(&first);
    feed_text(&first, surface_text);
    feed_text(&first, "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"comp");
    CHECK_EQ_U64(test, proto_idle(), 0);
    take_records(&first, proto_restart());
    CHECK_EQ_U64(test, proto_idle(), 1);
    feed_text(&first, surface_text);
    feed_text(&first, components_text);
    CHECK(test, describe(&first));
    CHECK_EQ_STR(test, first.text,
                 "hello catalog create commit delete commit create commit component:root children component:title property component:go "
                 "children property commit ");
    CHECK_EQ_U64(test, proto_failures(), 0);
}

static void a_lost_act_goes_to_the_core_as_an_error(ctest_t *test) {
    proto_start();
    proto_restart();
    uint32_t length = proto_act_lost();
    const RecordsError *record = (const void *)proto_outbox_address();
    CHECK(test, length > record->header.length);
    CHECK_EQ_U64(test, records_check((const uint8_t *)record, length), record->header.length);
    CHECK_EQ_U64(test, record->header.kind, records_kind_error);
    CHECK_EQ_U64(test, record->code, records_code_act_lost);
}

static void restart_without_surfaces_gives_nothing(ctest_t *test) {
    proto_start();
    capture_reset(&first);
    feed_text(&first, "not json\n{\"version\":");
    CHECK_EQ_U64(test, proto_restart(), 0);
    CHECK_EQ_U64(test, proto_idle(), 1);
    CHECK_EQ_U64(test, proto_json_take(), 0);
    feed_text(&first, surface_text);
    CHECK(test, describe(&first));
    CHECK_EQ_STR(test, first.text, "hello catalog create commit ");
}

static void discard_drops_a_partial_message(ctest_t *test) {
    proto_start();
    capture_reset(&first);
    feed_text(&first, surface_text);
    feed_text(&first, "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"main\",\"components\":[{\"id\":\"root\",");
    CHECK_EQ_U64(test, proto_idle(), 0);
    proto_discard();
    CHECK_EQ_U64(test, proto_idle(), 1);
    feed_text(&first, components_text);
    CHECK(test, describe(&first));
    CHECK_EQ_STR(test, first.text,
                 "hello catalog create commit component:root children component:title property component:go children property commit ");
    CHECK_EQ_U64(test, proto_failures(), 0);
}

static const char package_text[] =
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"nav\",\"catalogId\":\"io.github.simplesoftwareorg.jui.nav.v1\",\"components\":["
    "{\"id\":\"root\",\"component\":\"NavBar\",\"children\":[]}]}}\n"
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"overlay\",\"catalogId\":\"io.github.simplesoftwareorg.jui.overlay.v1\"}}\n"
    "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"table\",\"catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\"}}\n"
    "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"table\",\"components\":[{\"id\":\"root\",\"component\":\"Statistic\"}]}}\n";

static void package_catalogs_are_linked(ctest_t *test) {
    proto_start();
    capture_reset(&first);
    feed_text(&first, package_text);
    CHECK(test, describe(&first));
    CHECK_EQ_STR(test, first.text, "hello catalog create component:root children commit catalog create commit catalog create commit ");
    CHECK_EQ_U64(test, proto_failures(), 1);
    uint32_t length = proto_json_take();
    static const char expected[] = "{\"version\":\"1.0\",\"error\":{\"code\":\"VALIDATION_FAILED\",\"surfaceId\":\"table\","
                                   "\"path\":\"/components/0/value\",\"message\":\"root (Statistic): \\\"value\\\" is missing\"}}\n";
    CHECK_EQ_MEM(test, proto_json_outbox_address(), length, expected, strlen(expected));
}

static void capabilities_name_the_basic_extensions(ctest_t *test) {
    static char line[glue_json_inbox_bytes + 1];
    proto_start();
    uint32_t length = proto_capabilities();
    CHECK(test, length > 0 && length <= glue_json_inbox_bytes);
    memcpy(line, proto_json_inbox_address(), length);
    line[length] = 0;
    CHECK(test, strstr(line, "\"org_simplesoftware_jui_basic\":{\"Text\":[\"juiVerbatim\",\"juiTone\",\"juiStrong\",\"juiSize\"],\"TextField\":[\"readOnly\",\"maxLength\",\"disabled\"],") != NULL);
    CHECK(test, strstr(line, "\"io.github.simplesoftwareorg.jui.nav.v1\"") != NULL);
    CHECK(test, line[length - 1] == '\n');
}

static uint32_t call_record(void) {
    static uint8_t payload[256];
    static RecordsProgramWriter program;
    records_program_reset(&program);
    records_program_emit(&program, records_op_object, 0, 0);
    records_program_text(&program, records_op_call, (const uint8_t *)"@index", 6);
    records_program_resolve(&program, RECORDS_NO_CATALOG, RECORDS_NONE);
    uint32_t length = records_program_finish(&program, payload, sizeof payload);
    RecordsWriter writer;
    records_writer_open(&writer, proto_record_inbox_address(), proto_record_inbox_capacity(), 1);
    RecordsAgentCall *call = records_writer_start(&writer, records_kind_agent_call, 0);
    call->call_id = records_writer_tail(&writer, "c1", 2);
    call->program = records_writer_tail(&writer, payload, length);
    (void)records_writer_finish(&writer);
    return writer.used;
}

static void what_has_to_wait_stays_in_the_inbox(ctest_t *test) {
    proto_start();
    capture_reset(&first);
    feed_text(&first, surface_text);
    feed_text(&first, "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":");
    uint32_t length = call_record();
    CHECK(test, length > 0);
    CHECK_EQ_U64(test, proto_actions(length), 0);
    CHECK_EQ_U64(test, proto_record_inbox_capacity(), glue_record_inbox_bytes - length);
    CHECK_EQ_U64(test, proto_failures(), 0);
    CHECK_EQ_U64(test, proto_actions(glue_record_inbox_bytes), 0);
    CHECK_EQ_U64(test, proto_failures(), 1);
    feed_text(&first, "\"main\"}}\n");
    CHECK_EQ_U64(test, proto_actions(0), 0);
    CHECK_EQ_U64(test, proto_record_inbox_capacity(), glue_record_inbox_bytes);
    take_records(&first, proto_feed(0));
    CHECK(test, describe(&first));
    CHECK_EQ_STR(test, first.text, "hello catalog create commit delete commit error commit ? commit ");
}

CTEST_SUITE("glue",
            {"what_has_to_wait_stays_in_the_inbox", what_has_to_wait_stays_in_the_inbox},
            {"odd_chunks_give_the_records", odd_chunks_give_the_records},
            {"actions_give_json", actions_give_json},
            {"errors_wait_for_a_take", errors_wait_for_a_take},
            {"untaken_errors_never_block_input", untaken_errors_never_block_input},
            {"backpressure_loses_nothing", backpressure_loses_nothing},
            {"refusal_when_never_drained", refusal_when_never_drained},
            {"restart_deletes_the_open_surfaces", restart_deletes_the_open_surfaces},
            {"a_lost_act_goes_to_the_core_as_an_error", a_lost_act_goes_to_the_core_as_an_error},
            {"restart_without_surfaces_gives_nothing", restart_without_surfaces_gives_nothing},
            {"discard_drops_a_partial_message", discard_drops_a_partial_message},
            {"package_catalogs_are_linked", package_catalogs_are_linked},
            {"capabilities_name_the_basic_extensions", capabilities_name_the_basic_extensions})
