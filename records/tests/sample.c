#include <stddef.h>
#include <string.h>

#include "sample.h"

static RecordsProgramWriter program_writer;
static uint8_t program_bytes[1024];

static RecordsSpan tail_text(RecordsWriter *writer, const char *text) {
    return records_writer_tail(writer, text, (uint32_t)strlen(text));
}

static void push_text(uint32_t code, const char *text) {
    records_program_text(&program_writer, code, (const uint8_t *)text, (uint32_t)strlen(text));
}

uint32_t sample_program(uint8_t *out, uint32_t capacity, bool constant_only) {
    records_program_reset(&program_writer);
    if (constant_only) {
        push_text(records_op_string, "name");
        push_text(records_op_string, "submit");
        push_text(records_op_string, "count");
        records_program_number(&program_writer, 3.0);
        records_program_emit(&program_writer, records_op_object, 2, 0);
        return records_program_finish(&program_writer, out, capacity);
    }
    push_text(records_op_string, "Hello, ");
    push_text(records_op_path, "/user/name");
    push_text(records_op_string, "value");
    records_program_number(&program_writer, 2.5);
    records_program_emit(&program_writer, records_op_object, 1, 0);
    push_text(records_op_call, "formatNumber");
    records_program_resolve(&program_writer, 0, 1);
    records_program_emit(&program_writer, records_op_concat, 3, 0);
    return records_program_finish(&program_writer, out, capacity);
}

static void surface_records(RecordsWriter *writer) {
    RecordsHello *hello = records_writer_start(writer, records_kind_hello, 0);
    if (hello != NULL) {
        hello->layout_hash = records_layout_hash;
        hello->role = records_role_protocol;
    }
    (void)records_writer_finish(writer);
    RecordsCatalog *catalog = records_writer_start(writer, records_kind_catalog, 0);
    if (catalog != NULL) {
        catalog->type_count = 18;
        catalog->catalog_id = tail_text(writer, "https://a2ui.org/specification/v1_0/basic_catalog.json");
    }
    (void)records_writer_finish(writer);
    RecordsSurfaceCreate *create = records_writer_start(writer, records_kind_surface_create, 0);
    if (create != NULL) {
        create->surface = 3;
        create->surface_id = tail_text(writer, "main");
    }
    (void)records_writer_finish(writer);
}

static void component_records(RecordsWriter *writer) {
    RecordsComponent *component = records_writer_start(writer, records_kind_component, 0);
    if (component != NULL) {
        component->component = 7;
        component->property_count = 2;
        component->component_id = tail_text(writer, "greeting");
        component->type_name = tail_text(writer, "Text");
    }
    (void)records_writer_finish(writer);
    RecordsProperty *property = records_writer_start(writer, records_kind_property, 0);
    if (property != NULL) {
        property->component = 7;
        property->value = records_value_program;
        property->key_name = tail_text(writer, "text");
        property->text = records_writer_tail(writer, program_bytes, sample_program(program_bytes, sizeof program_bytes, false));
    }
    (void)records_writer_finish(writer);
}

static void children_record(RecordsWriter *writer) {
    static const uint32_t list[] = {7, 8, 9};
    RecordsChildren *children = records_writer_start(writer, records_kind_children, 0);
    if (children != NULL) {
        children->component = 6;
        children->template = RECORDS_NONE;
        children->count = 3;
        children->key_name = tail_text(writer, "children");
        children->list = records_writer_tail(writer, list, sizeof list);
    }
    (void)records_writer_finish(writer);
}

static void data_records(RecordsWriter *writer) {
    RecordsDataWrite *write = records_writer_start(writer, records_kind_data_write, 0);
    if (write != NULL) {
        write->value = records_value_string;
        write->path = tail_text(writer, "/user/name");
        write->text = tail_text(writer, "Ada");
    }
    (void)records_writer_finish(writer);
    RecordsDataDelete *erase = records_writer_start(writer, records_kind_data_delete, 0);
    if (erase != NULL) {
        erase->path = tail_text(writer, "/user/age");
    }
    (void)records_writer_finish(writer);
}

static void action_records(RecordsWriter *writer) {
    RecordsAction *action = records_writer_start(writer, records_kind_action, 5);
    if (action != NULL) {
        action->component = 7;
        action->time = 1766000000000ull;
        action->digest = 0x0123456789abcdefull;
        action->payload = records_writer_tail(writer, program_bytes, sample_program(program_bytes, sizeof program_bytes, true));
    }
    (void)records_writer_finish(writer);
    RecordsError *error = records_writer_start(writer, records_kind_error, 0);
    if (error != NULL) {
        error->code = records_code_data_error;
        error->surface = 3;
        error->component = RECORDS_NONE;
        error->path = tail_text(writer, "/user/0");
        error->message = tail_text(writer, "list index past the cap");
    }
    (void)records_writer_finish(writer);
}

static void input_records(RecordsWriter *writer) {
    RecordsPointer *pointer = records_writer_start(writer, records_kind_pointer, 0);
    if (pointer != NULL) {
        pointer->phase = records_pointer_down;
        pointer->pos_x = 640;
        pointer->pos_y = -64;
    }
    (void)records_writer_finish(writer);
    RecordsText *text = records_writer_start(writer, records_kind_text, 0);
    if (text != NULL) {
        text->phase = records_text_commit;
        text->text = tail_text(writer, "\xd0\x96");
    }
    (void)records_writer_finish(writer);
    RecordsCommit *commit = records_writer_start(writer, records_kind_commit, 0);
    if (commit != NULL) {
        commit->message = 1;
    }
    (void)records_writer_finish(writer);
}

static void call_records(RecordsWriter *writer) {
    RecordsFunctionCall *call = records_writer_start(writer, records_kind_function_call, 0);
    if (call != NULL) {
        call->surface = 3;
        call->call_id = tail_text(writer, "call-1");
        call->program = records_writer_tail(writer, program_bytes, sample_program(program_bytes, sizeof program_bytes, false));
    }
    (void)records_writer_finish(writer);
    RecordsFunctionResult *result = records_writer_start(writer, records_kind_function_result, 0);
    if (result != NULL) {
        result->call_id = tail_text(writer, "call-1");
        result->value = records_writer_tail(writer, program_bytes, sample_program(program_bytes, sizeof program_bytes, true));
    }
    (void)records_writer_finish(writer);
    RecordsSurfaceMetadata *metadata = records_writer_start(writer, records_kind_surface_metadata, 0);
    if (metadata != NULL) {
        metadata->surface = 3;
        metadata->metadata = records_writer_tail(writer, program_bytes, sample_program(program_bytes, sizeof program_bytes, true));
    }
    (void)records_writer_finish(writer);
}

static void agent_record(RecordsWriter *writer) {
    RecordsAgentCall *call = records_writer_start(writer, records_kind_agent_call, 0);
    if (call != NULL) {
        call->surface = 3;
        call->call_id = tail_text(writer, "agent-1");
        call->program = records_writer_tail(writer, program_bytes, sample_program(program_bytes, sizeof program_bytes, false));
    }
    (void)records_writer_finish(writer);
    RecordsOpenUrl *opened = records_writer_start(writer, records_kind_open_url, 0);
    if (opened != NULL) {
        opened->url = tail_text(writer, "https://example.org/");
    }
    (void)records_writer_finish(writer);
    RecordsAnswered *answered = records_writer_start(writer, records_kind_answered, 0);
    if (answered != NULL) {
        answered->input = 7;
    }
    (void)records_writer_finish(writer);
}

uint32_t sample_stream(uint8_t *buffer, uint32_t capacity) {
    RecordsWriter writer;
    records_writer_open(&writer, buffer, capacity, 1);
    surface_records(&writer);
    component_records(&writer);
    children_record(&writer);
    data_records(&writer);
    action_records(&writer);
    call_records(&writer);
    agent_record(&writer);
    input_records(&writer);
    return writer.failed ? 0 : writer.used;
}
