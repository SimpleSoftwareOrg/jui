#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

static const uint8_t response_id_path[] = "/functionCallId";
static const uint8_t response_error_path[] = "/error";

enum { error_has_code = 1, error_has_message = 2, error_complete = 3 };

typedef struct {
    uint32_t code;
    ProtocolText message;
} ResponseError;

static uint32_t fail_text(Protocol *protocol, const char *message, const uint8_t *path) {
    ProtocolText text = {path, text_size((const char *)path)};
    return protocol_fail_at(protocol, records_code_validation_failed, message, &text);
}

uint32_t response_value(Protocol *protocol, const JsonEvent *event) {
    if (event->kind == json_event_object_begin || event->kind == json_event_array_begin) {
        return program_begin(protocol, event);
    }
    records_program_reset(&protocol->program);
    program_scalar(protocol, event);
    protocol->message.has_value = true;
    return 0;
}

uint32_t response_program(Protocol *protocol, uint32_t slot) {
    protocol->message.has_value = protocol->message.has_value || slot == slot_response_value;
    protocol->message.has_error = protocol->message.has_error || slot == slot_response_error;
    return 0;
}

static bool error_member(const Protocol *protocol, const OpMember *member, ResponseError *error, uint32_t *found) {
    const RecordsOp *ops = protocol->program.ops;
    ProtocolText key = op_text(protocol, member->key);
    ProtocolText value = op_text(protocol, member->value);
    if (ops[member->value].code != records_op_string || member->start != member->value) {
        return false;
    }
    if (text_is(&key, "code")) {
        error->code = records_code_expression_error;
        *found |= error_has_code;
    } else if (text_is(&key, "message")) {
        error->message = value;
        *found |= error_has_message;
    }
    return true;
}

static bool error_parts(const Protocol *protocol, ResponseError *error) {
    const RecordsProgramWriter *program = &protocol->program;
    uint32_t root = program->op_count > 0 ? program->op_count - 1 : 0;
    uint32_t found = 0;
    if (program->op_count == 0 || program->ops[root].code != records_op_object) {
        return false;
    }
    OpMember member = op_member_last(program->ops, root);
    for (uint32_t i = 0; i < program->ops[root].count; i++) {
        if (!error_member(protocol, &member, error, &found)) {
            return false;
        }
        member = op_member_previous(program->ops, &member);
    }
    return found == error_complete;
}

static uint32_t outbox_full(Protocol *protocol) {
    return protocol_fail(protocol, records_code_validation_failed, "Message exceeds the record outbox");
}

static uint32_t write_response(Protocol *protocol, uint32_t entry, const ResponseError *error) {
    ProtocolOutbox *outbox = &protocol->outbox;
    ProtocolText ident = name_text(&protocol->message.call_id);
    RecordsFunctionResult *result = outbox_start(outbox, records_kind_function_result);
    if (result == NULL) {
        return outbox_full(protocol);
    }
    result->header.cause = protocol->calls.cause[entry];
    result->code = error->code;
    result->call_id = outbox_tail(outbox, ident.bytes, ident.length);
    result->message = outbox_tail(outbox, error->message.bytes, error->message.length);
    uint32_t code = error->code == 0 ? program_store(protocol, &result->value) : 0;
    if (code == 0 && !outbox_finish(outbox)) {
        return outbox_full(protocol);
    }
    return code;
}

uint32_t commit_response(Protocol *protocol) {
    ProtocolMessage *message = &protocol->message;
    ResponseError error = {0, {NULL, 0}};
    if (!message->call_id.present) {
        return fail_text(protocol, "functionCallId is required", response_id_path);
    }
    if (message->has_value == message->has_error) {
        return fail_text(protocol, "agentFunctionResponse needs either value or error", (const uint8_t *)"");
    }
    if (message->has_error && !error_parts(protocol, &error)) {
        return fail_text(protocol, "error needs a code and a message string", response_error_path);
    }
    ProtocolText ident = name_text(&message->call_id);
    uint32_t entry = calls_find(protocol, &ident);
    message->ignored = entry == RECORDS_NONE;
    return message->ignored ? 0 : write_response(protocol, entry, &error);
}

void response_settle(Protocol *protocol) {
    ProtocolText ident = name_text(&protocol->message.call_id);
    calls_release(protocol, calls_find(protocol, &ident));
}
