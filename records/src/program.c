#include <stddef.h>
#include <string.h>

#include "records/records.h"

_Static_assert(sizeof(RecordsOp) == records_size_op, "RecordsOp");
_Static_assert(sizeof(RecordsProgram) == records_program_header_bytes, "RecordsProgram");
_Static_assert(sizeof(double) == records_size_number, "double");

static const uint32_t constant_ops = ((uint32_t)1 << records_op_null) | ((uint32_t)1 << records_op_true) | ((uint32_t)1 << records_op_false) |
                                     ((uint32_t)1 << records_op_number) | ((uint32_t)1 << records_op_string) | ((uint32_t)1 << records_op_list) |
                                     ((uint32_t)1 << records_op_object);

static bool text_fits(const RecordsOp *instruction, uint32_t pool_start, uint32_t length) {
    if (instruction->length == 0) {
        return instruction->offset == 0;
    }
    return instruction->offset >= pool_start && instruction->offset <= length && instruction->length <= length - instruction->offset;
}

static bool number_fits(const RecordsOp *instruction, uint32_t pool_start, uint32_t length) {
    bool inside = instruction->offset >= pool_start && length >= records_size_number && instruction->offset <= length - records_size_number;
    return inside && instruction->length == records_size_number;
}

static bool function_fits(const RecordsOp *instruction, uint32_t pool_start, uint32_t length) {
    bool catalog = instruction->count < records_cap_catalog || instruction->count == RECORDS_NO_CATALOG;
    bool function = instruction->index < records_cap_function || instruction->index == RECORDS_NONE;
    return catalog && function && instruction->length > 0 && text_fits(instruction, pool_start, length);
}

static bool operand_fits(const RecordsOp *instruction, uint32_t pool_start, uint32_t length) {
    switch (records_op_shapes[instruction->code].operand) {
    case records_operand_text:
        return text_fits(instruction, pool_start, length);
    case records_operand_number:
        return number_fits(instruction, pool_start, length);
    case records_operand_component:
        return instruction->index < records_cap_component;
    case records_operand_function:
        return function_fits(instruction, pool_start, length);
    default:
        return true;
    }
}

static uint64_t pops_of(const RecordsOp *instruction) {
    const RecordsOpShape *shape = &records_op_shapes[instruction->code];
    if (shape->pops_kind == records_pops_count) {
        return instruction->count;
    }
    if (shape->pops_kind == records_pops_pairs) {
        return (uint64_t)instruction->count + instruction->count;
    }
    return shape->pops;
}

static bool op_fits(const RecordsOp *instruction, uint32_t pool_start, uint32_t length, bool constant_only) {
    if (instruction->code == 0 || instruction->code >= records_op_count) {
        return false;
    }
    if (constant_only && ((constant_ops >> instruction->code) & 1) == 0) {
        return false;
    }
    return operand_fits(instruction, pool_start, length);
}

static bool head_fits(const uint8_t *program, uint32_t length, RecordsProgram *head) {
    if (program == NULL || length < records_program_header_bytes) {
        return false;
    }
    memcpy(head, program, sizeof *head);
    if (head->op_count == 0 || head->op_count > records_cap_program_ops || head->pool_bytes > records_program_pool_bytes) {
        return false;
    }
    return length == records_program_header_bytes + head->op_count * records_size_op + head->pool_bytes;
}

static bool stack_steps(const uint8_t *program, uint32_t length, const RecordsProgram *head, bool constant_only) {
    uint32_t pool_start = records_program_header_bytes + head->op_count * records_size_op;
    uint64_t depth = 0;
    for (uint32_t i = 0; i < head->op_count; i++) {
        RecordsOp instruction;
        memcpy(&instruction, program + records_program_header_bytes + i * records_size_op, sizeof instruction);
        if (!op_fits(&instruction, pool_start, length, constant_only)) {
            return false;
        }
        uint64_t pops = pops_of(&instruction);
        if (pops > depth || depth - pops + records_op_shapes[instruction.code].pushes > records_cap_program_stack) {
            return false;
        }
        depth = depth - pops + records_op_shapes[instruction.code].pushes;
    }
    return depth == 1;
}

bool records_program_check(const uint8_t *program, uint32_t length, bool constant_only) {
    RecordsProgram head = {0, 0};
    return head_fits(program, length, &head) && stack_steps(program, length, &head, constant_only);
}

bool records_program_op(const uint8_t *program, uint32_t length, uint32_t position, RecordsOp *instruction) {
    RecordsProgram head = {0, 0};
    if (!head_fits(program, length, &head) || position >= head.op_count) {
        return false;
    }
    memcpy(instruction, program + records_program_header_bytes + position * records_size_op, sizeof *instruction);
    return true;
}

void records_program_reset(RecordsProgramWriter *writer) {
    writer->op_count = 0;
    writer->pool_used = 0;
    writer->failed = false;
}

static RecordsOp *next_op(RecordsProgramWriter *writer, uint32_t code, uint32_t count) {
    if (writer->op_count >= records_cap_program_ops || code == 0 || code >= records_op_count) {
        writer->failed = true;
        return NULL;
    }
    RecordsOp *instruction = &writer->ops[writer->op_count];
    writer->op_count++;
    memset(instruction, 0, sizeof *instruction);
    instruction->code = code;
    instruction->count = count;
    return instruction;
}

static uint32_t pool_append(RecordsProgramWriter *writer, const void *bytes, uint32_t length) {
    uint32_t offset = writer->pool_used;
    if (length > records_program_pool_bytes - offset) {
        writer->failed = true;
        return 0;
    }
    memcpy(writer->pool + offset, bytes, length);
    writer->pool_used = offset + length;
    return offset;
}

void records_program_emit(RecordsProgramWriter *writer, uint32_t code, uint32_t count, uint32_t index) {
    RecordsOp *instruction = next_op(writer, code, count);
    if (instruction != NULL) {
        instruction->index = index;
    }
}

void records_program_text(RecordsProgramWriter *writer, uint32_t code, const uint8_t *text, uint32_t length) {
    bool call = code == records_op_call;
    RecordsOp *instruction = next_op(writer, code, call ? RECORDS_NO_CATALOG : 0);
    if (instruction == NULL) {
        return;
    }
    instruction->index = call ? RECORDS_NONE : 0;
    if (length > 0) {
        instruction->offset = pool_append(writer, text, length);
        instruction->length = length;
    }
}

void records_program_number(RecordsProgramWriter *writer, double value) {
    RecordsOp *instruction = next_op(writer, records_op_number, 0);
    if (instruction != NULL) {
        instruction->offset = pool_append(writer, &value, records_size_number);
        instruction->length = records_size_number;
    }
}

void records_program_resolve(RecordsProgramWriter *writer, uint32_t catalog, uint32_t function) {
    RecordsOp *last = writer->op_count == 0 ? NULL : &writer->ops[writer->op_count - 1];
    if (last == NULL || last->code != records_op_call || (catalog >= records_cap_catalog && catalog != RECORDS_NO_CATALOG)) {
        writer->failed = true;
        return;
    }
    last->count = catalog;
    last->index = function;
}

static bool pooled(const RecordsOp *instruction) {
    uint8_t operand = records_op_shapes[instruction->code].operand;
    bool text = operand == records_operand_text || operand == records_operand_function;
    return operand == records_operand_number || (text && instruction->length > 0);
}

uint32_t records_program_finish(const RecordsProgramWriter *writer, uint8_t *out, uint32_t capacity) {
    uint32_t pool_start = records_program_header_bytes + writer->op_count * records_size_op;
    if (writer->failed || writer->op_count == 0 || capacity < pool_start || writer->pool_used > capacity - pool_start) {
        return 0;
    }
    RecordsProgram head = {writer->op_count, writer->pool_used};
    memcpy(out, &head, sizeof head);
    for (uint32_t i = 0; i < writer->op_count; i++) {
        RecordsOp instruction = writer->ops[i];
        instruction.offset += pooled(&instruction) ? pool_start : 0;
        memcpy(out + records_program_header_bytes + i * records_size_op, &instruction, sizeof instruction);
    }
    if (writer->pool_used > 0) {
        memcpy(out + pool_start, writer->pool, writer->pool_used);
    }
    return pool_start + writer->pool_used;
}
