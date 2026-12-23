#include <string.h>

#include "ctest/ctest.h"
#include "kit.h"

enum {
    slot_root,
    slot_add,
    slot_label,
    url_bytes = 128
};

static JuiEngine engine;
static RecordsProgramWriter writer;
static uint8_t program[1024];

static void text_op(uint32_t code, const char *text) {
    records_program_text(&writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

enum {
    usage_enter = records_key_named_base + records_named_enter,
    usage_tab = records_key_named_base + records_named_tab,
    usage_space = ' '
};

static JuiBytes open_program(const char *url, bool bound) {
    records_program_reset(&writer);
    text_op(records_op_string, "functionCall");
    text_op(records_op_string, "url");
    if (bound) {
        text_op(records_op_path, "/target");
    } else {
        text_op(records_op_string, url);
    }
    records_program_emit(&writer, records_op_object, 1, 0);
    text_op(records_op_call, "openUrl");
    records_program_resolve(&writer, 0, RECORDS_NONE);
    records_program_emit(&writer, records_op_object, 1, 0);
    JuiBytes bytes = {program, records_program_finish(&writer, program, sizeof program)};
    return bytes;
}

static void screen(const char *url, bool bound) {
    static const uint32_t root[] = {slot_add};
    static const uint32_t label[] = {slot_label};
    jui_engine_init(&engine);
    kit_create(&engine);
    kit_viewport(&engine, 400, 300);
    kit_component(&engine, slot_root, "root", "Column");
    kit_children(&engine, slot_root, root, 1);
    kit_component(&engine, slot_add, "add", "Button");
    kit_children(&engine, slot_add, label, 1);
    kit_component(&engine, slot_label, "label", "Text");
    kit_text(&engine, slot_label, "text", "Open");
    kit_program(&engine, slot_add, "action", open_program(url, bound));
    if (bound) {
        kit_data_text(&engine, "/target", url);
    }
    jui_engine_frame(&engine);
}

static void press(void) {
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    uint32_t node = kit_node_of(&engine, slot_add);
    kit_click(&engine, sdk_left(engine.frame.point[node]) + 2, sdk_top(engine.frame.point[node]) + 2);
    jui_engine_frame(&engine);
}

static void click_only(void) {
    jui_engine_outbox_clear(&engine);
    jui_engine_frame(&engine);
    uint32_t node = kit_node_of(&engine, slot_add);
    kit_click(&engine, sdk_left(engine.frame.point[node]) + 2, sdk_top(engine.frame.point[node]) + 2);
}

static const RecordsHeader *first_record(uint32_t *length) {
    JuiBytes outbox = jui_engine_outbox(&engine);
    if (outbox.length < records_header_bytes) {
        *length = 0;
        return NULL;
    }
    const void *view = outbox.bytes;
    const RecordsHeader *header = view;
    *length = outbox.length;
    return header;
}

static bool holds_text(const uint8_t *bytes, uint32_t length, const char *text) {
    uint32_t wanted = (uint32_t)strlen(text);
    for (uint32_t start = 0; start + wanted <= length; start++) {
        if (memcmp(bytes + start, text, wanted) == 0) {
            return true;
        }
    }
    return false;
}

static void https_action_emits_one_open_url_record(ctest_t *test) {
    screen("https://example.org/pull/614", false);
    press();
    uint32_t length = 0;
    const RecordsHeader *header = first_record(&length);
    CHECK(test, header != NULL && header->kind == records_kind_open_url);
    CHECK_EQ_U64(test, header != NULL ? header->length : 0, length);
    if (header == NULL || header->kind != records_kind_open_url) {
        return;
    }
    const void *view = header;
    const RecordsOpenUrl *record = view;
    const char *before = "https://example.org/pull/614";
    uint32_t wanted = (uint32_t)strlen(before);
    const uint8_t *url = records_span_bytes(header, record->url);
    CHECK(test, record->url.length == wanted && memcmp(url, before, wanted) == 0);
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

static void url_comes_from_evaluated_arguments(ctest_t *test) {
    screen("https://example.org/bound?x=1", true);
    click_only();
    kit_data_text(&engine, "/target", "https://changed.example/later");
    jui_engine_frame(&engine);
    uint32_t length = 0;
    const RecordsHeader *header = first_record(&length);
    CHECK(test, header != NULL && header->kind == records_kind_open_url);
    if (header == NULL || header->kind != records_kind_open_url) {
        return;
    }
    const void *view = header;
    const RecordsOpenUrl *record = view;
    const char *before = "https://example.org/bound?x=1";
    uint32_t wanted = (uint32_t)strlen(before);
    const uint8_t *url = records_span_bytes(header, record->url);
    CHECK(test, record->url.length == wanted && memcmp(url, before, wanted) == 0);
}

static uint32_t opened_by(uint32_t usage) {
    screen("https://example.org/keys", false);
    kit_key(&engine, usage_tab, 0);
    jui_engine_frame(&engine);
    jui_engine_outbox_clear(&engine);
    kit_key(&engine, usage, 0);
    jui_engine_frame(&engine);
    uint32_t length = 0;
    const RecordsHeader *header = first_record(&length);
    return header != NULL && header->kind == records_kind_open_url ? 1 : 0;
}

static void enter_and_space_activate(ctest_t *test) {
    CHECK_EQ_U64(test, opened_by(usage_enter), 1);
    CHECK_EQ_U64(test, opened_by(usage_space), 1);
}

static void held(ctest_t *test, uint32_t usage) {
    screen("https://example.org/pull/614", false);
    jui_engine_outbox_clear(&engine);
    kit_key(&engine, usage_tab, 0);
    jui_engine_frame(&engine);
    jui_engine_outbox_clear(&engine);
    kit_key(&engine, usage, 0);
    jui_engine_frame(&engine);
    for (uint32_t repeat = 0; repeat < 20; repeat++) {
        kit_key_held(&engine, usage);
        jui_engine_frame(&engine);
    }
    uint32_t length = 0;
    const RecordsHeader *header = first_record(&length);
    CHECK(test, header != NULL && header->kind == records_kind_open_url);
    CHECK_EQ_U64(test, header != NULL ? header->length : 0, length);
}

static void a_held_key_opens_one_link_and_says_nothing(ctest_t *test) {
    held(test, usage_enter);
    held(test, usage_space);
}

static void an_event_leaves_no_activation_behind(ctest_t *test) {
    screen("https://example.org/pull/614", false);
    click_only();
    CHECK(test, !engine.activating);
    CHECK(test, !engine.key_repeated);
}

static void other_schemes_emit_an_error_record(ctest_t *test) {
    screen("http://example.org/plain", false);
    press();
    uint32_t length = 0;
    const RecordsHeader *header = first_record(&length);
    CHECK(test, header != NULL && header->kind == records_kind_error);
    CHECK_EQ_U64(test, header != NULL ? header->length : 0, length);
    if (header == NULL || header->kind != records_kind_error) {
        return;
    }
    const void *view = header;
    const RecordsError *record = view;
    CHECK_EQ_U64(test, record->code, records_code_expression_error);
    CHECK_EQ_U64(test, record->surface, kit_surface);
    const uint8_t *message = records_span_bytes(header, record->message);
    CHECK(test, holds_text(message, record->message.length, "Unsupported URL scheme"));
    CHECK_EQ_U64(test, engine.frame.refused, 0);
}

CTEST_SUITE("open_url",
            {"https_action_emits_one_open_url_record", https_action_emits_one_open_url_record},
            {"url_comes_from_evaluated_arguments", url_comes_from_evaluated_arguments},
            {"enter_and_space_activate", enter_and_space_activate},
            {"a_held_key_opens_one_link_and_says_nothing", a_held_key_opens_one_link_and_says_nothing},
            {"an_event_leaves_no_activation_behind", an_event_leaves_no_activation_behind},
            {"other_schemes_emit_an_error_record", other_schemes_emit_an_error_record})
