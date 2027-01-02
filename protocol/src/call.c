#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"
#include "rt/conv.h"

enum { index_pattern_ops = 3, index_wrapper_ops = 2 };

static uint32_t value_range(const ProtocolFrame *frame, uint32_t special, uint32_t *start) {
    uint32_t key = frame->special_key[special];
    if (key == RECORDS_NONE || frame->special_end[special] == RECORDS_NONE) {
        *start = 0;
        return 0;
    }
    *start = key + 1;
    return frame->special_end[special] - *start;
}

static uint32_t call_catalog(Protocol *protocol, const ProtocolFrame *frame, uint32_t *catalog) {
    uint32_t start = frame->special_key[special_catalog];
    *catalog = RECORDS_NO_CATALOG;
    if (start == RECORDS_NONE) {
        return call_at_root(protocol) ? protocol_fail_value(protocol, records_code_validation_failed, "callFunction requires catalogId", NULL) : 0;
    }
    if (!op_is_string(protocol, start, frame->special_end[special_catalog])) {
        return protocol_fail(protocol, records_code_validation_failed, "catalogId must be a string");
    }
    ProtocolText text = op_text(protocol, start + 1);
    *catalog = text.length <= protocol_id_cap ? catalog_add(protocol, &text) : RECORDS_NONE;
    return *catalog == RECORDS_NONE ? protocol_fail(protocol, records_code_validation_failed, "Catalog cap reached") : 0;
}

static uint32_t check_call(Protocol *protocol, const ProtocolFrame *frame, uint32_t *count) {
    uint32_t start = 0;
    if (!op_is_string(protocol, frame->special_key[special_call], frame->special_end[special_call])) {
        return protocol_fail(protocol, records_code_validation_failed, "@call must be a string");
    }
    *count = value_range(frame, special_args, &start);
    if (*count > 0 && protocol->program.ops[start + *count - 1].code != records_op_object) {
        return protocol_fail(protocol, records_code_validation_failed, "args must be an object");
    }
    if (frame->special_key[special_args] != RECORDS_NONE && *count == 0) {
        return protocol_fail(protocol, records_code_validation_failed, "args must be an object");
    }
    memcpy(protocol->scratch, protocol->program.ops + start, *count * sizeof(RecordsOp));
    return 0;
}

static bool index_offset(Protocol *protocol, uint32_t *count) {
    const RecordsOp *first = &protocol->scratch[0];
    const RecordsOp *last = &protocol->scratch[*count - 1];
    ProtocolText key = {protocol->program.pool + first->offset, first->length};
    if (*count < index_pattern_ops || first->code != records_op_string || !text_is(&key, "offset") || last->count != 1) {
        return false;
    }
    *count -= index_wrapper_ops;
    memmove(protocol->scratch, protocol->scratch + 1, *count * sizeof(RecordsOp));
    return true;
}

static uint32_t reduce_index(Protocol *protocol, ProtocolFrame *frame, uint32_t count) {
    RecordsProgramWriter *program = &protocol->program;
    bool empty = count == 1 && protocol->scratch[0].code == records_op_object && protocol->scratch[0].count == 0;
    uint32_t kept = empty ? 0 : count;
    if (kept > 0 && !index_offset(protocol, &kept)) {
        return protocol_fail(protocol, records_code_validation_failed, "@index only takes an offset");
    }
    memcpy(program->ops + frame->op_start, protocol->scratch, kept * sizeof(RecordsOp));
    program->op_count = frame->op_start + kept;
    if (kept == 0) {
        records_program_number(program, 0.0);
    }
    records_program_emit(program, records_op_index, 0, 0);
    return 0;
}

static uint32_t template_member(const Protocol *protocol, uint32_t count) {
    const RecordsOp *ops = protocol->scratch;
    OpMember member = op_member_last(ops, count - 1);
    for (uint32_t i = 0; i < ops[count - 1].count; i++) {
        ProtocolText key = {protocol->program.pool + ops[member.key].offset, ops[member.key].length};
        ProtocolText value = {protocol->program.pool + ops[member.value].offset, ops[member.value].length};
        bool string = ops[member.value].code == records_op_string && member.start == member.value;
        if (text_is(&key, "value")) {
            return string && template_wanted(&value) ? member.value : RECORDS_NONE;
        }
        member = op_member_previous(ops, &member);
    }
    return RECORDS_NONE;
}

static void append_ops(RecordsProgramWriter *program, const RecordsOp *ops, uint32_t count) {
    if (count > records_cap_program_ops - program->op_count) {
        program->failed = true;
        return;
    }
    memcpy(program->ops + program->op_count, ops, count * sizeof(RecordsOp));
    program->op_count += count;
}

static uint32_t place_args(Protocol *protocol, const ProtocolFrame *frame, uint32_t count, const RecordsOp *name) {
    RecordsProgramWriter *program = &protocol->program;
    ProtocolText text = {program->pool + name->offset, name->length};
    uint32_t value = count > 0 && text_is(&text, "formatString") ? template_member(protocol, count) : RECORDS_NONE;
    uint32_t head = value == RECORDS_NONE ? count : value;
    memcpy(program->ops + frame->op_start, protocol->scratch, head * sizeof(RecordsOp));
    program->op_count = frame->op_start + head;
    if (value == RECORDS_NONE) {
        return 0;
    }
    uint32_t code = template_compile(protocol, &protocol->scratch[value], name->count);
    append_ops(program, protocol->scratch + value + 1, count - value - 1);
    return code;
}

static uint32_t emit_call(Protocol *protocol, const ProtocolFrame *frame, uint32_t count, const RecordsOp *resolved) {
    RecordsProgramWriter *program = &protocol->program;
    RecordsOp name = program->ops[frame->special_key[special_call] + 1];
    name.code = records_op_call;
    name.count = resolved->count;
    name.index = resolved->index;
    uint32_t code = place_args(protocol, frame, count, &name);
    if (count == 0) {
        records_program_emit(program, records_op_object, 0, 0);
    }
    records_program_text(program, records_op_call, NULL, 0);
    if (!program->failed) {
        program->ops[program->op_count - 1] = name;
    }
    return code;
}

__attribute__((minsize)) uint32_t program_reduce_call(Protocol *protocol, ProtocolFrame *frame) {
    uint32_t count = 0;
    uint32_t catalog = RECORDS_NO_CATALOG;
    uint32_t code = check_call(protocol, frame, &count);
    code = code == 0 ? call_catalog(protocol, frame, &catalog) : code;
    if (code != 0) {
        return code;
    }
    ProtocolText text = op_text(protocol, frame->special_key[special_call] + 1);
    if (text_is(&text, "@index")) {
        return reduce_index(protocol, frame, count);
    }
    RecordsOp resolved = {records_op_call, conv_low_u16(catalog), RECORDS_NONE, 0, 0};
    code = function_resolve(protocol, &text, count, &resolved);
    return code == 0 ? emit_call(protocol, frame, count, &resolved) : code;
}
