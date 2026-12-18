#include "parts.h"

static void emit_value(RecordsProgramWriter *writer, const PropertyInput *input, uint32_t choice) {
    if (choice > 0) {
        records_program_number(writer, choice);
    } else if (input->value == records_value_boolean) {
        records_program_emit(writer, input->number > 0 || input->number < 0 ? records_op_true : records_op_false, 0, 0);
    } else if (input->value == records_value_number) {
        records_program_number(writer, input->number);
    } else if (input->value == records_value_string) {
        records_program_text(writer, records_op_string, input->text.bytes, input->text.length);
    } else {
        records_program_emit(writer, records_op_null, 0, 0);
    }
}

JuiBytes parts_property_program(JuiEngine *engine, const PropertyInput *input) {
    JuiBytes program = {engine->payload, 0};
    if (input->value == records_value_program) {
        bool valid = records_program_check(input->text.bytes, input->text.length, false);
        program.bytes = input->text.bytes;
        program.length = valid ? input->text.length : 0;
        return program;
    }
    uint32_t choice = input->value == records_value_string ? parts_enum_value(input->kind, input->key, input->text) : 0;
    RecordsProgramWriter *writer = &engine->expr.writer;
    records_program_reset(writer);
    emit_value(writer, input, choice);
    program.length = records_program_finish(writer, engine->payload, jui_payload_bytes);
    return program;
}
