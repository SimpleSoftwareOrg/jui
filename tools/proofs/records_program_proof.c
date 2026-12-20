#include <string.h>

#include "records/records.h"
#include "tools/proofs/proof.h"

enum {
    program_capacity = records_program_header_bytes + 3 * records_size_op + records_size_number,
    program_words = program_capacity / sizeof(uint32_t)
};

static uint32_t storage[program_words];

static bool operand_inside(const RecordsOp *instruction, uint32_t length) {
    uint32_t operand = records_op_shapes[instruction->code].operand;
    bool text = operand == records_operand_text || operand == records_operand_function || operand == records_operand_number;
    return !text || instruction->length == 0 || (uint64_t)instruction->offset + instruction->length <= length;
}

static void check_ops(const uint8_t *program, uint32_t length, uint32_t count) {
    for (uint32_t position = 0; position < count; position++) {
        RecordsOp instruction;
        bool read = records_program_op(program, length, position, &instruction);
        __CPROVER_assert(read, "every op of an accepted program reads back");
        __CPROVER_assert(instruction.code > 0 && instruction.code < records_op_count, "every op of an accepted program is known");
        __CPROVER_assert(operand_inside(&instruction, length), "every operand of an accepted program lies inside it");
    }
}

int main(void) {
    const uint8_t *program = (const uint8_t *)storage;
    uint32_t length = proof_bytes((uint8_t *)storage, program_capacity);
    bool constant_only = nondet_byte() != 0;
    if (!records_program_check(program, length, constant_only)) {
        return 0;
    }
    RecordsProgram head = {0, 0};
    memcpy(&head, program, sizeof head);
    __CPROVER_assert(head.op_count > 0 && head.op_count <= records_cap_program_ops, "an accepted program has ops");
    check_ops(program, length, head.op_count);
    return 0;
}
