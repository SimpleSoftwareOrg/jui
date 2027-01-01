#include <stddef.h>
#include <string.h>

#include "records/records.h"
#include "rt/conv.h"

typedef struct {
    uint8_t code;
    uint8_t catalog;
    uint16_t wide;
    uint16_t offset;
    uint16_t length;
} PackedOp;

enum { packed_no_catalog = UINT8_MAX, packed_no_function = UINT16_MAX };

enum {
    packed_program_most = records_program_header_bytes + records_cap_program_ops * records_size_op + records_program_pool_bytes,
    packed_name_room = 2048
};

_Static_assert(sizeof(PackedOp) == records_size_op, "PackedOp");
_Static_assert((uint32_t)records_cap_catalog < (uint32_t)packed_no_catalog, "a call packs its catalog");
_Static_assert((uint32_t)records_cap_function < (uint32_t)packed_no_function, "a call packs its function");
_Static_assert(records_cap_program_ops <= UINT16_MAX && records_cap_component <= UINT16_MAX, "a count and a component pack into 16 bits");
_Static_assert(packed_program_most <= UINT16_MAX, "an offset packs");
_Static_assert(sizeof(RecordsProperty) + packed_program_most + packed_name_room <= records_cap_record_bytes, "the longest program fits one record");
_Static_assert(sizeof(RecordsProgram) == records_program_header_bytes, "RecordsProgram");
_Static_assert(sizeof(double) == records_size_number, "double");

static const uint32_t constant_ops = ((uint32_t)1 << records_op_null) | ((uint32_t)1 << records_op_true) | ((uint32_t)1 << records_op_false) |
                                     ((uint32_t)1 << records_op_number) | ((uint32_t)1 << records_op_string) | ((uint32_t)1 << records_op_list) |
                                     ((uint32_t)1 << records_op_object);

static uint8_t operand_of(uint32_t code) {
    return code < records_op_count ? records_op_shapes[code].operand : records_operand_none;
}

void records_op_pack(const RecordsOp *instruction, uint8_t *out) {
    uint8_t operand = operand_of(instruction->code);
    PackedOp packed = {conv_low_u8(instruction->code), 0, instruction->count, instruction->offset, instruction->length};
    if (operand == records_operand_function) {
        packed.catalog = instruction->count == RECORDS_NO_CATALOG ? packed_no_catalog : conv_low_u8(instruction->count);
    }
    if (operand == records_operand_function || operand == records_operand_component) {
        packed.wide = conv_at_most_u16(instruction->index);
    }
    memcpy(out, &packed, sizeof packed);
}

void records_op_read(const uint8_t *program, uint32_t position, RecordsOp *instruction) {
    PackedOp packed;
    memcpy(&packed, program + records_program_header_bytes + position * records_size_op, sizeof packed);
    *instruction = (RecordsOp){packed.code, packed.wide, 0, packed.offset, packed.length};
    if (packed.code == records_op_call) {
        instruction->count = packed.catalog == packed_no_catalog ? RECORDS_NO_CATALOG : packed.catalog;
        instruction->index = packed.wide == packed_no_function ? RECORDS_NONE : packed.wide;
    } else if (packed.code == records_op_component) {
        instruction->count = 0;
        instruction->index = packed.wide;
    }
}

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

uint64_t records_op_pops(const RecordsOp *instruction) {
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
        records_op_read(program, i, &instruction);
        if (!op_fits(&instruction, pool_start, length, constant_only)) {
            return false;
        }
        uint64_t pops = records_op_pops(&instruction);
        if (pops > depth) {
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
    records_op_read(program, position, instruction);
    return true;
}

void records_program_reset(RecordsProgramWriter *writer) {
    writer->op_count = 0;
    writer->pool_used = 0;
    writer->failed = false;
}

static RecordsOp *next_op(RecordsProgramWriter *writer, uint32_t code, uint32_t count) {
    if (writer->op_count >= records_cap_program_ops || code == 0 || code >= records_op_count || count > UINT16_MAX) {
        writer->failed = true;
        return NULL;
    }
    RecordsOp *instruction = &writer->ops[writer->op_count];
    writer->op_count++;
    memset(instruction, 0, sizeof *instruction);
    instruction->code = code & UINT16_MAX;
    instruction->count = count & UINT16_MAX;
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
        instruction->offset = conv_at_most_u16(pool_append(writer, text, length));
        instruction->length = conv_at_most_u16(length);
    }
}

void records_program_number(RecordsProgramWriter *writer, double value) {
    RecordsOp *instruction = next_op(writer, records_op_number, 0);
    if (instruction != NULL) {
        instruction->offset = conv_low_u16(pool_append(writer, &value, records_size_number));
        instruction->length = records_size_number;
    }
}

void records_program_resolve(RecordsProgramWriter *writer, uint32_t catalog, uint32_t function) {
    RecordsOp *last = writer->op_count == 0 ? NULL : &writer->ops[writer->op_count - 1];
    if (last == NULL || last->code != records_op_call || (catalog >= records_cap_catalog && catalog != RECORDS_NO_CATALOG)) {
        writer->failed = true;
        return;
    }
    last->count = conv_low_u16(catalog);
    last->index = function;
}

static uint32_t freed_by(const RecordsProgramWriter *writer, uint32_t position) {
    const RecordsOp *instruction = &writer->ops[position];
    if (instruction->code == records_op_concat) {
        return instruction->count;
    }
    if (instruction->code != records_op_call || position == 0 || writer->ops[position - 1].code != records_op_object) {
        return instruction->code == records_op_index ? 1 : 0;
    }
    uint32_t pairs = writer->ops[position - 1].count;
    return pairs + pairs + 1;
}

uint32_t records_program_held(const RecordsProgramWriter *writer) {
    uint32_t held = 0;
    uint32_t most = 0;
    for (uint32_t i = 0; i < writer->op_count; i++) {
        uint32_t freed = freed_by(writer, i);
        held = (held > freed ? held - freed : 0) + 1;
        most = held > most ? held : most;
    }
    return most;
}

static bool pooled(const RecordsOp *instruction) {
    uint8_t operand = operand_of(instruction->code);
    return operand == records_operand_number || (operand != records_operand_none && operand != records_operand_component && instruction->length > 0);
}

uint32_t records_program_finish(const RecordsProgramWriter *writer, uint8_t *out, uint32_t capacity) {
    uint32_t pool_start = records_program_header_bytes + writer->op_count * records_size_op;
    if (writer->failed || writer->op_count == 0 || capacity < pool_start || writer->pool_used > capacity - pool_start) {
        return 0;
    }
    RecordsProgram head = {conv_at_most_u16(writer->op_count), conv_at_most_u16(writer->pool_used)};
    memcpy(out, &head, sizeof head);
    for (uint32_t i = 0; i < writer->op_count; i++) {
        RecordsOp instruction = writer->ops[i];
        instruction.offset = conv_at_most_u16(instruction.offset + (pooled(&instruction) ? pool_start : 0));
        records_op_pack(&instruction, out + records_program_header_bytes + i * records_size_op);
    }
    if (writer->pool_used > 0) {
        memcpy(out + pool_start, writer->pool, writer->pool_used);
    }
    return pool_start + writer->pool_used;
}

static uint32_t placed_before(const RecordsProgramWriter *writer, uint32_t position, const uint8_t *out) {
    const RecordsOp *wanted = &writer->ops[position];
    for (uint32_t i = 0; i < position; i++) {
        const RecordsOp *earlier = &writer->ops[i];
        bool same = earlier->length == wanted->length && pooled(earlier);
        if (same && memcmp(writer->pool + earlier->offset, writer->pool + wanted->offset, wanted->length) == 0) {
            RecordsOp found;
            records_op_read(out, i, &found);
            return found.offset;
        }
    }
    return 0;
}

typedef struct {
    uint8_t *bytes;
    uint32_t used;
    uint32_t capacity;
} Placing;

static bool place(const RecordsProgramWriter *writer, uint32_t position, Placing *out) {
    RecordsOp instruction = writer->ops[position];
    if (pooled(&instruction)) {
        uint32_t earlier = placed_before(writer, position, out->bytes);
        const uint8_t *text = writer->pool + instruction.offset;
        instruction.offset = conv_at_most_u16(earlier != 0 ? earlier : out->used);
        if (earlier == 0) {
            if (instruction.length > out->capacity - out->used) {
                return false;
            }
            memcpy(out->bytes + out->used, text, instruction.length);
            out->used += instruction.length;
        }
    }
    records_op_pack(&instruction, out->bytes + records_program_header_bytes + position * records_size_op);
    return true;
}

uint32_t records_program_share(const RecordsProgramWriter *writer, uint8_t *out, uint32_t capacity) {
    uint32_t pool_start = records_program_header_bytes + writer->op_count * records_size_op;
    Placing placing = {out, pool_start, capacity};
    bool fits = !writer->failed && writer->op_count > 0 && capacity >= pool_start;
    for (uint32_t i = 0; fits && i < writer->op_count; i++) {
        fits = place(writer, i, &placing);
    }
    if (!fits) {
        return 0;
    }
    RecordsProgram head = {conv_at_most_u16(writer->op_count), conv_at_most_u16(placing.used - pool_start)};
    memcpy(out, &head, sizeof head);
    return placing.used;
}
