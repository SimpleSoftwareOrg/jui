#include "edit.h"
#include "history.h"

#include <string.h>

enum {
    resolved_cap = 4,
    resolved_bytes = 256
};

static uint8_t resolved[resolved_cap][resolved_bytes];
static uint32_t resolved_next;
static uint32_t content_clock;

void jui_frame_content_changed(JuiEngine *engine) {
    content_clock++;
    engine->content_revision = content_clock;
}

bool context_whole_path_raw(uint32_t node, const uint8_t *bytes, uint32_t length_in, JuiBytes *path) {
    const JuiEngine *engine = context_engine();
    uint8_t *out = resolved[resolved_next];
    resolved_next = (resolved_next + 1) % resolved_cap;
    uint32_t length = resolved_bytes;
    if (!jui_data_pointer(&engine->data, engine->frame.context[node], out, &length) || length + 1 + length_in > resolved_bytes) {
        return false;
    }
    out[length] = '/';
    memcpy(out + length + 1, bytes, length_in);
    *path = (JuiBytes){out, length + 1 + length_in};
    return true;
}

bool context_slot_path(uint32_t node, uint32_t slot, JuiBytes *path) {
    if (!context_node(node)) {
        return false;
    }
    JuiBytes program = jui_component_field(&context_engine()->tables, context_engine()->frame.row[node], slot);
    RecordsOp instruction = {0, 0, 0, 0, 0};
    uint32_t position = 0;
    bool single = records_program_op(program.bytes, program.length, 0, &instruction) && !records_program_op(program.bytes, program.length, 1, &instruction);
    if (!single || !jui_expr_next_path(program, &position, path) || path->length == 0) {
        return false;
    }
    return path->bytes[0] == '/' || context_whole_path(node, *path, path);
}

JuiSpace jui_frame_payload(const JuiEngine *engine) {
    uint32_t start = engine->writer.used + sizeof(RecordsAction);
    return start < jui_outbox_bytes ? (JuiSpace){engine->writer.buffer + start, jui_outbox_bytes - start} : (JuiSpace){0, 0};
}

uint32_t sdk_writes(SdkNode node, uint32_t slot) {
    JuiBytes path = {0, 0};
    return !context_engine()->call_unheld && context_slot_path(node, slot, &path) ? 1 : 0;
}

uint32_t sdk_holds(SdkNode node) {
    return context_node(node) && !context_engine()->call_unheld ? 1 : 0;
}

void context_batch_open(LocalBatch *batch, uint32_t node) {
    JuiEngine *engine = context_engine();
    records_writer_open(&batch->writer, engine->local, sizeof engine->local, engine->input_cause);
    engine->typed.stale = true;
    batch->surface = jui_component_surface(&engine->tables, engine->frame.row[node]);
    batch->quiet = engine->history_quiet;
    engine->history_quiet = false;
    batch->masked = edit_masked(node);
    batch->emptied = false;
    batch->turned = false;
    batch->node = node;
}

void context_batch_put_raw(LocalBatch *batch, const uint8_t *path, uint32_t path_length, const LocalValue *value) {
    uint32_t cause = context_engine()->input_cause;
    RecordsDataWrite *record = records_writer_start(&batch->writer, records_kind_data_write, cause);
    if (record == 0) {
        return;
    }
    batch->turned = value->kind == records_value_boolean;
    batch->emptied = value->text.length == 0 && !(value->number > 0 || value->number < 0);
    record->surface = batch->surface;
    record->value = value->kind;
    record->number = value->number;
    record->path = records_writer_tail(&batch->writer, path, path_length);
    record->text = records_writer_tail(&batch->writer, value->text.bytes, value->text.length);
    uint32_t length = records_writer_finish(&batch->writer);
    (void)length;
}

static void note_change(const LocalBatch *batch) {
    const JuiEngine *engine = context_engine();
    const JuiFrame *frame = &engine->frame;
    const JuiA11y *entry = context_a11y(batch->node);
    if (batch->turned && (entry == 0 || (entry->flags & sdk_a11y_has_checked) == 0)) {
        return;
    }
    context_set_local_flags(batch->node, 1u << context_flag_emptied, batch->emptied);
    if (batch->surface < jui_surface_cap && engine->notices[batch->surface].sent) {
        context_set_late(batch->node, jui_frame_hinted_by(frame, batch->node));
    }
    uint32_t node = batch->node;
    while (context_node(node) && !jui_frame_hinted_invalid(frame, node)) {
        node = frame->parent[node];
    }
    uint32_t item = context_node(node) ? frame->parent[node] : jui_row_none;
    if (context_node(item)) {
        context_set_local_flags(item, 1u << context_flag_changed, true);
    }
}

void context_batch_apply(const LocalBatch *batch) {
    JuiEngine *engine = context_engine();
    if (engine->focus.keyboard == jui_focus_unseen) {
        return;
    }
    if (batch->masked) {
        history_pass_masked(batch);
    } else if (!batch->quiet) {
        history_record(batch);
    }
    note_change(batch);
    uint32_t offset = 0;
    while (!batch->writer.failed && offset + sizeof(RecordsHeader) <= batch->writer.used) {
        const RecordsDataWrite *record = (const void *)(engine->local + offset);
        (void)jui_frame_typed(engine, record, true);
        JuiApplyStatus status = jui_frame_data_write(engine, record);
        (void)status;
        offset += record->header.length;
    }
}

void context_write_raw(uint32_t node, const uint8_t *path, uint32_t length, const LocalValue *value) {
    LocalBatch batch;
    context_batch_open(&batch, node);
    context_batch_put_raw(&batch, path, length, value);
    context_batch_apply(&batch);
}

void sdk_write_scaled(SdkNode node, uint32_t slot, int32_t value, uint32_t scale) {
    JuiBytes path = {0, 0};
    if (scale > 0 && context_target_path(node, slot, &path)) {
        LocalValue local = {records_value_number, (double)value / scale, {0, 0}};
        context_write(node, path, &local);
    }
    context_clear_quiet();
}

bool jui_frame_holds(uint32_t node, uint32_t slot, int64_t most) {
    JuiValue value;
    context_eval(node, slot, &value);
    return jui_expr_held_raw(&value, most);
}

int32_t sdk_number_scaled(SdkNode node, uint32_t slot, uint32_t scale) {
    JuiValue value;
    context_eval(node, slot, &value);
    return jui_expr_scaled_raw(&value, scale);
}

void sdk_write_flag(SdkNode node, uint32_t slot, uint32_t value) {
    JuiBytes path = {0, 0};
    if (context_target_path(node, slot, &path)) {
        LocalValue local = {records_value_boolean, value != 0 ? 1 : 0, {0, 0}};
        context_write(node, path, &local);
    } else if (context_slot_unbound(node, slot)) {
        context_set_local_flags(node, 1u << slot, value != 0);
    }
    context_clear_quiet();
}

void sdk_write_wide(SdkNode node, uint32_t slot, int64_t value) {
    JuiBytes path = {0, 0};
    if (context_target_path(node, slot, &path)) {
        LocalValue local = {records_value_number, (double)value, {0, 0}};
        context_write(node, path, &local);
    }
    context_clear_quiet();
}

void sdk_write_number(SdkNode node, uint32_t slot, int32_t value) {
    sdk_write_wide(node, slot, value);
}

static const double decimal_base = 10.0;

static double number_of(JuiNumber number) {
    double value = (double)number.mantissa;
    for (uint32_t i = 0; i < number.scale && i < jui_data_scale_cap; i++) {
        value /= decimal_base;
    }
    return value;
}

static LocalValue value_of(uint32_t node, uint32_t source) {
    JuiValue value;
    context_eval(node, source, &value);
    LocalValue local = {records_value_string, 0, {0, 0}};
    if (value.type == jui_type_bool) {
        local.kind = records_value_boolean;
        local.number = value.flag ? 1 : 0;
    } else if (value.type == jui_type_number) {
        local.kind = records_value_number;
        local.number = number_of(value.number);
    } else {
        local.text = context_text(node, source);
    }
    return local;
}

void sdk_write_to(SdkNode node, SdkNode owner, uint32_t target, uint32_t source) {
    JuiBytes path = {0, 0};
    if (!context_node(node) || !context_target_path(owner, target, &path)) {
        context_clear_quiet();
        return;
    }
    LocalValue value = value_of(node, source);
    context_write(owner, path, &value);
}
