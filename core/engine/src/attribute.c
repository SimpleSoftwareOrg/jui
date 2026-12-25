#include "parts.h"

#include <string.h>

enum {
    live_count = 3
};

static const char *const live_names[live_count] = {"off", "polite", "assertive"};
static const uint8_t live_sizes[live_count] = {3, 6, 9};

static bool starts_with(JuiBytes text, const char *prefix) {
    size_t length = strlen(prefix);
    return text.length > length && memcmp(text.bytes, prefix, length) == 0;
}

bool parts_attribute_record_raw(const uint8_t *bytes, uint32_t length) {
    return starts_with((JuiBytes){bytes, length}, "@accessibility/");
}

static void copy_op(RecordsProgramWriter *writer, const uint8_t *program, const RecordsOp *instruction) {
    uint8_t operand = records_op_shapes[instruction->code].operand;
    if (operand == records_operand_text) {
        records_program_text(writer, instruction->code, program + instruction->offset, instruction->length);
    } else if (operand == records_operand_function) {
        records_program_text(writer, instruction->code, program + instruction->offset, instruction->length);
        records_program_resolve(writer, instruction->count, instruction->index);
    } else if (operand == records_operand_number) {
        double value = 0;
        memcpy(&value, program + instruction->offset, sizeof value);
        records_program_number(writer, value);
    } else {
        records_program_emit(writer, instruction->code, instruction->count, instruction->index);
    }
}

static void copy_ops(RecordsProgramWriter *writer, JuiBytes program, uint32_t count) {
    RecordsOp instruction;
    for (uint32_t position = 0; position < count && records_program_op(program.bytes, program.length, position, &instruction); position++) {
        copy_op(writer, program.bytes, &instruction);
    }
}

static uint32_t members_of(JuiBytes existing) {
    RecordsOp instruction;
    if (existing.length == 0 || !records_program_check(existing.bytes, existing.length, false)) {
        return 0;
    }
    uint32_t last = 0;
    while (records_program_op(existing.bytes, existing.length, last, &instruction)) {
        last++;
    }
    bool object = last > 0 && records_program_op(existing.bytes, existing.length, last - 1, &instruction) && instruction.code == records_op_object;
    return object ? last - 1 : 0;
}

static uint32_t members_count(JuiBytes existing, uint32_t ops) {
    RecordsOp instruction;
    return ops > 0 && records_program_op(existing.bytes, existing.length, ops, &instruction) ? instruction.count : 0;
}

static void put_live(RecordsProgramWriter *writer, double number) {
    for (uint32_t index = 0; index < live_count; index++) {
        if (number == (double)index) {
            records_program_text(writer, records_op_string, (const uint8_t *)live_names[index], live_sizes[index]);
            return;
        }
    }
    records_program_text(writer, records_op_string, (const uint8_t *)live_names[0], live_sizes[0]);
}

static void put_value(RecordsProgramWriter *writer, const PropertyInput *input) {
    if (input->value == records_value_program && records_program_check(input->text.bytes, input->text.length, false)) {
        copy_ops(writer, input->text, input->text.length);
    } else if (input->value == records_value_boolean) {
        records_program_emit(writer, input->number > 0 || input->number < 0 ? records_op_true : records_op_false, 0, 0);
    } else if (input->value == records_value_number) {
        put_live(writer, input->number);
    } else if (input->value == records_value_string) {
        records_program_text(writer, records_op_string, input->text.bytes, input->text.length);
    } else {
        records_program_emit(writer, records_op_null, 0, 0);
    }
}

JuiBytes parts_attribute_program(JuiEngine *engine, JuiBytes existing, const PropertyInput *input) {
    JuiBytes program = {engine->payload, 0};
    JuiBytes name = {input->key.bytes + strlen("@accessibility/"), input->key.length - strlen("@accessibility/")};
    RecordsProgramWriter *writer = &engine->expr.writer;
    uint32_t ops = members_of(existing);
    uint32_t members = members_count(existing, ops);
    records_program_reset(writer);
    copy_ops(writer, existing, ops);
    records_program_text(writer, records_op_string, name.bytes, name.length);
    put_value(writer, input);
    records_program_emit(writer, records_op_object, members + 1, 0);
    program.length = records_program_finish(writer, engine->payload, jui_payload_bytes);
    return program;
}
