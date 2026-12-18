#include <stddef.h>
#include <string.h>

#include "protocol/src/internal.h"

enum { object_pair = 2 };

static uint32_t op_pops(const RecordsOp *instruction) {
    if (instruction->code == 0 || instruction->code >= records_op_count) {
        return 0;
    }
    const RecordsOpShape *shape = &records_op_shapes[instruction->code];
    if (shape->pops_kind == records_pops_count) {
        return instruction->count;
    }
    return shape->pops_kind == records_pops_pairs ? instruction->count * object_pair : shape->pops;
}

uint32_t op_subtree_start(const RecordsOp *ops, uint32_t end) {
    uint32_t need = 1;
    uint32_t start = end + 1;
    while (need > 0 && start > 0) {
        start--;
        need = need - 1 + op_pops(&ops[start]);
    }
    return start;
}

OpMember op_member_last(const RecordsOp *ops, uint32_t object) {
    OpMember member = {object, object, object};
    return op_member_previous(ops, &member);
}

OpMember op_member_previous(const RecordsOp *ops, const OpMember *after) {
    OpMember member = {RECORDS_NONE, RECORDS_NONE, RECORDS_NONE};
    if (after->key == 0 || after->key == RECORDS_NONE) {
        return member;
    }
    member.value = after->key - 1;
    uint32_t start = op_subtree_start(ops, member.value);
    member.key = start > 0 ? start - 1 : RECORDS_NONE;
    member.start = start;
    return member;
}

static bool pooled(const RecordsOp *instruction) {
    uint8_t operand = records_op_shapes[instruction->code].operand;
    bool text = operand == records_operand_text || operand == records_operand_function;
    return operand == records_operand_number || (text && instruction->length > 0);
}

static bool load_op(RecordsProgramWriter *program, const uint8_t *blob, uint32_t length, uint32_t index) {
    RecordsOp instruction = {0, 0, 0, 0, 0};
    if (!records_program_op(blob, length, index, &instruction)) {
        return false;
    }
    uint32_t pool_start = records_program_header_bytes + program->op_count * records_size_op;
    instruction.offset -= pooled(&instruction) ? pool_start : 0;
    program->ops[index] = instruction;
    return true;
}

bool program_load(Protocol *protocol, const uint8_t *blob, uint32_t length) {
    RecordsProgramWriter *program = &protocol->program;
    RecordsProgram head = {0, 0};
    memcpy(&head, blob, sizeof head);
    uint32_t pool_start = records_program_header_bytes + head.op_count * records_size_op;
    bool fits = head.op_count > 0 && head.op_count <= records_cap_program_ops && pool_start <= length;
    if (!fits || head.pool_bytes > length - pool_start || head.pool_bytes > records_program_pool_bytes) {
        return false;
    }
    records_program_reset(program);
    program->op_count = head.op_count;
    bool loaded = true;
    for (uint32_t i = 0; i < head.op_count && loaded; i++) {
        loaded = load_op(program, blob, length, i);
    }
    memcpy(program->pool, blob + pool_start, head.pool_bytes);
    program->pool_used = head.pool_bytes;
    return loaded;
}
