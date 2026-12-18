#include "context.h"

#include <string.h>

bool context_slot_path(uint32_t node, uint32_t slot, JuiBytes *path) {
    if (!context_node(node)) {
        return false;
    }
    JuiBytes program = jui_component_field(&context_engine()->tables, context_engine()->frame.row[node], slot);
    RecordsOp instruction = {0, 0, 0, 0, 0};
    uint32_t position = 0;
    bool single = records_program_op(program.bytes, program.length, 0, &instruction) && !records_program_op(program.bytes, program.length, 1, &instruction);
    if (!single || !jui_expr_next_path(program, &position, path)) {
        return false;
    }
    return path->length > 0 && path->bytes[0] == '/';
}

void context_write(uint32_t node, JuiBytes path, const LocalValue *value) {
    JuiEngine *engine = context_engine();
    RecordsWriter writer;
    records_writer_open(&writer, engine->local, sizeof engine->local, engine->input_cause);
    RecordsDataWrite *record = records_writer_start(&writer, records_kind_data_write, engine->input_cause);
    if (record == 0) {
        return;
    }
    record->surface = jui_component_surface(&engine->tables, engine->frame.row[node]);
    record->value = value->kind;
    record->number = value->number;
    record->path = records_writer_tail(&writer, path.bytes, path.length);
    record->text = records_writer_tail(&writer, value->text.bytes, value->text.length);
    if (records_writer_finish(&writer) > 0) {
        JuiApplyStatus status = jui_frame_data_write(engine, record);
        (void)status;
    }
}

void sdk_write_flag(SdkNode node, uint32_t slot, uint32_t value) {
    JuiBytes path = {0, 0};
    if (context_slot_path(node, slot, &path)) {
        LocalValue local = {records_value_boolean, value != 0 ? 1 : 0, {0, 0}};
        context_write(node, path, &local);
    }
}

void sdk_write_number(SdkNode node, uint32_t slot, int32_t value) {
    JuiBytes path = {0, 0};
    if (context_slot_path(node, slot, &path)) {
        LocalValue local = {records_value_number, value, {0, 0}};
        context_write(node, path, &local);
    }
}
