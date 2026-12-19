#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { payload_depth = 2 };

static const uint8_t call_id_path[] = "/functionCallId";
static const uint8_t call_function_path[] = "/callFunction";
static const uint8_t call_surface_path[] = "/surfaceId";

bool call_requested(const Protocol *protocol) {
    return protocol->message.kind == message_call_renderer_function;
}

bool call_at_root(const Protocol *protocol) {
    const ProtocolMessage *message = &protocol->message;
    return call_requested(protocol) && message->depth > 0 && message->frames[message->depth - 1].context == context_payload;
}

void call_refuse(Protocol *protocol) {
    protocol->message.answer = protocol->message.answer || !protocol->message.failed;
}

uint32_t call_id_value(Protocol *protocol, const JsonEvent *event) {
    ProtocolText text = {event->text, event->length};
    if (event->kind != json_event_string) {
        return protocol_fail(protocol, records_code_validation_failed, "functionCallId must be a string");
    }
    if (!name_set(&protocol->message.call_id, &text)) {
        return protocol_fail(protocol, records_code_validation_failed, "Identifier exceeds the atom caps");
    }
    return 0;
}

uint32_t call_finish(Protocol *protocol) {
    protocol->message.has_call = true;
    return 0;
}

static uint32_t fail_text(Protocol *protocol, uint32_t code, const char *message, const uint8_t *path) {
    ProtocolText text = {path, text_size((const char *)path)};
    return protocol_fail_at(protocol, code, message, &text);
}

static uint32_t call_shape(Protocol *protocol) {
    const RecordsProgramWriter *program = &protocol->program;
    if (program->failed) {
        return 0;
    }
    for (uint32_t i = 0; i < program->op_count; i++) {
        if (program->ops[i].code == records_op_index) {
            call_refuse(protocol);
            return fail_text(protocol, records_code_execution_error, "@index is only available in a list template", call_function_path);
        }
    }
    bool called = program->op_count > 0 && program->ops[program->op_count - 1].code == records_op_call;
    return called ? 0 : fail_text(protocol, records_code_validation_failed, "callFunction requires @call", call_function_path);
}

static uint32_t call_surface(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    message->surface = message->surface_id.present ? surface_find(protocol, &message->surface_id) : RECORDS_NONE;
    if (message->surface_id.present && message->surface == RECORDS_NONE) {
        call_refuse(protocol);
        return fail_text(protocol, records_code_invalid_function_call, "Surface is not active", call_surface_path);
    }
    return 0;
}

static uint32_t write_call(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    ProtocolOutbox *outbox = &protocol->outbox;
    RecordsFunctionCall *record = outbox_start(outbox, records_kind_function_call);
    if (record == NULL) {
        return protocol_fail(protocol, records_code_validation_failed, "Message exceeds the record outbox");
    }
    record->surface = message->surface;
    record->call_id = outbox_tail(outbox, message->call_id.text, message->call_id.length);
    uint32_t code = program_store(protocol, &record->program);
    if (code == 0 && !outbox_finish(outbox)) {
        return protocol_fail(protocol, records_code_validation_failed, "Message exceeds the record outbox");
    }
    return code;
}

uint32_t commit_call(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    if (!message->call_id.present) {
        return fail_text(protocol, records_code_validation_failed, "functionCallId is required", call_id_path);
    }
    if (!message->has_call) {
        return fail_text(protocol, records_code_validation_failed, "callFunction is required", call_function_path);
    }
    uint32_t code = call_shape(protocol);
    code = code != 0 ? code : call_surface(protocol);
    return code != 0 ? code : write_call(protocol);
}

uint32_t call_defer(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    message->failed = true;
    message->deferred = true;
    message->scan_payload = message->depth >= payload_depth && message->frames[payload_depth].context == context_payload;
    message->scan_id = false;
    return message->result.code;
}

static void scan_value(ProtocolMessage *message, const JsonEvent *event, uint32_t depth) {
    ProtocolText text = {event->text, event->length};
    bool wanted = message->scan_id && event->kind == json_event_string && depth == payload_depth && !message->call_id.present;
    if (wanted && !name_set(&message->call_id, &text)) {
        message->call_id.present = false;
    }
}

void call_scan(Protocol *protocol, const JsonEvent *event) {
    ProtocolMessage *message = &protocol->message;
    uint32_t depth = protocol->tokenizer.depth - batch_base(protocol);
    ProtocolText text = {event->text, event->length};
    bool key = event->kind == json_event_key;
    if (key && depth == 1) {
        message->scan_payload = text_is(&text, "callRendererFunction");
    }
    scan_value(message, event, depth);
    message->scan_id = key && depth == payload_depth && message->scan_payload && text_is(&text, "functionCallId");
}

static uint32_t answer_code(uint32_t code) {
    if (code == records_code_recursion_limit_exceeded) {
        return records_code_execution_error;
    }
    bool invalid = code == records_code_validation_failed || code == records_code_catalog_not_found || code == records_code_catalog_error;
    return invalid ? records_code_invalid_function_call : code;
}

static void write_envelope_error(ProtocolWriter *writer, const ProtocolMessage *message, uint32_t code, const ProtocolText *text) {
    const ProtocolResult *result = &message->result;
    writer_text(writer, "{\"version\":\"1.0\",\"error\":{\"code\":");
    writer_string(writer, (const uint8_t *)records_code_names[code], text_size(records_code_names[code]));
    writer_member(writer, message->call_id.present ? "functionCallId" : "surfaceId", false);
    writer_string(writer, message->call_id.text, message->call_id.present ? message->call_id.length : 0);
    if (result->path_length > 0) {
        writer_member(writer, "path", false);
        writer_string(writer, result->path, result->path_length);
    }
    writer_member(writer, "message", false);
    writer_string(writer, text->bytes, text->length);
    writer_text(writer, "}}\n");
}

void call_answer(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    uint32_t code = message->result.code;
    bool answer = (message->answer || code == records_code_recursion_limit_exceeded) && message->call_id.present;
    ProtocolText text = {(const uint8_t *)message->result.message, text_size(message->result.message)};
    ProtocolText call_id = name_text(&message->call_id);
    ProtocolWriter writer = json_writer(protocol);
    if (answer) {
        response_open(&writer, &call_id);
        response_error(&writer, answer_code(code), &text);
        writer_text(&writer, "\n");
    } else {
        write_envelope_error(&writer, message, answer_code(code), &text);
    }
    json_commit(protocol, &writer);
    protocol->errors += writer.failed ? 0 : 1;
    protocol->refused += writer.failed ? 1 : 0;
    message->deferred = false;
}
