#ifndef JUI_RECORDS_PROGRAM_H
#define JUI_RECORDS_PROGRAM_H

#include "records/records.h"

typedef struct {
    uint8_t pops_kind;
    uint8_t pops;
    uint8_t pushes;
    uint8_t operand;
} RecordsOpShape;

typedef struct {
    RecordsOp ops[records_cap_program_ops];
    uint8_t pool[records_program_pool_bytes];
    uint32_t op_count;
    uint32_t pool_used;
    bool failed;
} RecordsProgramWriter;

extern const RecordsOpShape records_op_shapes[records_op_count];

bool records_program_check(const uint8_t *program, uint32_t length, bool constant_only);
bool records_program_op(const uint8_t *program, uint32_t length, uint32_t position, RecordsOp *instruction);

void records_program_reset(RecordsProgramWriter *writer);
void records_program_emit(RecordsProgramWriter *writer, uint32_t code, uint32_t count, uint32_t index);
void records_program_text(RecordsProgramWriter *writer, uint32_t code, const uint8_t *text, uint32_t length);
void records_program_number(RecordsProgramWriter *writer, double value);
void records_program_resolve(RecordsProgramWriter *writer, uint32_t catalog, uint32_t function);
uint32_t records_program_finish(const RecordsProgramWriter *writer, uint8_t *out, uint32_t capacity);

#endif
