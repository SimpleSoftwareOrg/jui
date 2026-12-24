#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { single_value_ops = 2 };

static const char *const special_names[protocol_special_count] = {"@path", "@call", "args", "catalogId"};

ProtocolText op_text(const Protocol *protocol, uint32_t entry) {
    const RecordsOp *instruction = &protocol->program.ops[entry];
    ProtocolText text = {protocol->program.pool + instruction->offset, instruction->length};
    return text;
}

bool op_is_string(const Protocol *protocol, uint32_t start, uint32_t end) {
    return start != RECORDS_NONE && end == start + single_value_ops && protocol->program.ops[start + 1].code == records_op_string;
}

uint32_t program_begin(Protocol *protocol, const JsonEvent *event) {
    records_program_reset(&protocol->program);
    ProtocolFrame *frame = frame_push(protocol, context_value, event->kind == json_event_array_begin);
    frame->op_start = 0;
    return 0;
}

void program_scalar(Protocol *protocol, const JsonEvent *event) {
    RecordsProgramWriter *program = &protocol->program;
    if (event->kind == json_event_string) {
        records_program_text(program, records_op_string, event->text, event->length);
    } else if (event->kind == json_event_number) {
        ProtocolText text = {event->text, event->length};
        records_program_number(program, number_parse(&text));
    } else {
        uint32_t code = event->kind == json_event_true ? records_op_true : records_op_false;
        records_program_emit(program, event->kind == json_event_null ? records_op_null : code, 0, 0);
    }
}

static void member_done(Protocol *protocol, ProtocolFrame *frame) {
    if (!frame->is_array && frame->current < special_none) {
        frame->special_end[frame->current] = protocol->program.op_count;
    }
}

static void count_entry(Protocol *protocol, const ProtocolFrame *frame) {
    ProtocolComponent *component = &protocol->message.component;
    const RecordsProgramWriter *program = &protocol->program;
    if (frame->is_array && protocol->message.frames[protocol->message.depth - 1].context == context_component) {
        component->entries = frame->elements;
        component->entries_fit = program->failed || program->op_count >= records_cap_program_ops ? component->entries_fit : frame->elements - 1;
    }
}

uint32_t program_value(Protocol *protocol, ProtocolFrame *frame, const JsonEvent *event) {
    count_entry(protocol, frame);
    if (protocol->message.component.listing && list_keeps(protocol, event)) {
        return list_item(protocol, event);
    }
    if (event->kind == json_event_object_begin || event->kind == json_event_array_begin) {
        ProtocolFrame *child = frame_push(protocol, context_value, event->kind == json_event_array_begin);
        child->op_start = protocol->program.op_count;
        return 0;
    }
    program_scalar(protocol, event);
    member_done(protocol, frame);
    return 0;
}

static bool reserved_value_key(const ProtocolText *key) {
    bool reserved = key->length > 0 && key->bytes[0] == '@' && (key->length == 1 || key->bytes[1] != '@');
    return reserved && !text_is(key, "@path") && !text_is(key, "@call");
}

static uint32_t literal_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    frame->current = special_none;
    frame->pending++;
    frame->members++;
    records_program_text(&protocol->program, records_op_string, key->bytes, key->length);
    return 0;
}

static uint32_t value_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    if (reserved_value_key(key)) {
        return protocol_fail(protocol, records_code_invalid_reserved_key, "Unrecognized reserved key in value");
    }
    frame->current = special_none;
    for (uint32_t i = 0; i < protocol_special_count; i++) {
        frame->current = text_is(key, special_names[i]) ? i : frame->current;
    }
    frame->pending += frame->current == special_none ? 1 : 0;
    if (frame->current < special_none) {
        frame->special_key[frame->current] = protocol->program.op_count;
        frame->special_end[frame->current] = RECORDS_NONE;
    }
    frame->members++;
    uint32_t escape = key->length > 1 && key->bytes[0] == '@' && key->bytes[1] == '@' ? 1 : 0;
    records_program_text(&protocol->program, records_op_string, key->bytes + escape, key->length - escape);
    return 0;
}

uint32_t program_key(Protocol *protocol, ProtocolFrame *frame, const ProtocolText *key) {
    bool literal = protocol->message.kind == message_agent_function_response;
    return literal ? literal_key(protocol, frame, key) : value_key(protocol, frame, key);
}

static uint32_t extra_members(const ProtocolFrame *frame, bool is_path) {
    uint32_t extra = frame->pending;
    if (is_path) {
        extra += frame->special_key[special_args] != RECORDS_NONE ? 1 : 0;
        extra += frame->special_key[special_catalog] != RECORDS_NONE ? 1 : 0;
    }
    return extra;
}

static bool escapes_valid(const ProtocolText *text) {
    for (uint32_t i = 0; i < text->length; i++) {
        bool escaped = i + 1 < text->length && (text->bytes[i + 1] == '0' || text->bytes[i + 1] == '1');
        if (text->bytes[i] == '~' && !escaped) {
            return false;
        }
    }
    return true;
}

static uint32_t reduce_path(Protocol *protocol, ProtocolFrame *frame) {
    RecordsProgramWriter *program = &protocol->program;
    uint32_t start = frame->special_key[special_path];
    if (!op_is_string(protocol, start, frame->special_end[special_path])) {
        return protocol_fail(protocol, records_code_validation_failed, "@path must be a string");
    }
    ProtocolText path = op_text(protocol, start + 1);
    if (!escapes_valid(&path)) {
        return protocol_fail(protocol, records_code_validation_failed, "Invalid path syntax");
    }
    RecordsOp binding = program->ops[start + 1];
    binding.code = records_op_path;
    program->ops[frame->op_start] = binding;
    program->op_count = frame->op_start + 1;
    return 0;
}

static uint32_t reduce_object(Protocol *protocol, ProtocolFrame *frame) {
    bool has_path = frame->special_key[special_path] != RECORDS_NONE;
    bool has_call = frame->special_key[special_call] != RECORDS_NONE;
    if (!has_path && !has_call) {
        records_program_emit(&protocol->program, records_op_object, frame->members, 0);
        return 0;
    }
    if (has_path && has_call) {
        return protocol_fail(protocol, records_code_validation_failed, "A value cannot be both @path and @call");
    }
    if (protocol->strict && extra_members(frame, has_path) > 0) {
        return protocol_fail(protocol, records_code_validation_failed, "Unknown member in a binding or call");
    }
    return has_path ? reduce_path(protocol, frame) : program_reduce_call(protocol, frame);
}

static uint32_t value_finished(Protocol *protocol) {
    ProtocolFrame *parent = frame_top(protocol);
    if (parent->context == context_component) {
        return property_finish(protocol);
    }
    if (parent->context == context_accessibility) {
        return accessibility_finish(protocol);
    }
    if (parent->context == context_payload && protocol->message.kind == message_agent_function_response) {
        return response_program(protocol, parent->current);
    }
    if (parent->context == context_payload) {
        return parent->current == slot_metadata ? metadata_finish(protocol) : call_finish(protocol);
    }
    member_done(protocol, parent);
    return 0;
}

uint32_t program_close(Protocol *protocol, ProtocolFrame *frame) {
    uint32_t code = 0;
    if (protocol->message.component.listing) {
        return list_close(protocol, frame);
    }
    if (protocol->program.failed) {
        code = 0;
    } else if (frame->is_array) {
        records_program_emit(&protocol->program, records_op_list, frame->elements, 0);
    } else {
        code = reduce_object(protocol, frame);
    }
    if (code != 0) {
        return code;
    }
    frame_pop(protocol);
    return value_finished(protocol);
}
