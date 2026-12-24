#include "core/frame/identity.h"
#include "runner.h"

enum {
    halves = 2,
    access_bytes = 64
};

static _Alignas(8) uint8_t access_buffer[access_bytes];
static RecordsWriter access_writer;
static uint32_t access_sequence = UINT32_MAX / halves;

static uint32_t identity_of(const JuiFrame *frame, uint32_t node, const AccessStep *step) {
    if (step->row == RECORDS_NONE) {
        return jui_frame_identity(frame, node);
    }
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        bool same = frame->row[entry->node] == frame->row[node] && invariant_place(frame, entry->node) == invariant_place(frame, node);
        if (same && entry->row == step->row && entry->column == step->column) {
            return jui_frame_row_identity(frame, entry);
        }
    }
    return 0;
}

bool runner_a11y(const AccessStep *step) {
    session_frame();
    const JuiEngine *engine = session_engine();
    uint32_t node = runner_node(engine, step->slot, step->item);
    uint32_t identity = node != RECORDS_NONE ? identity_of(&engine->frame, node, step) : 0;
    if (identity == 0) {
        return fprintf(stderr, "a11y: component slot %u item %u row %u column %u is not on screen\n", step->slot, step->item, step->row, step->column) < 0;
    }
    records_writer_open(&access_writer, access_buffer, sizeof access_buffer, access_sequence);
    access_sequence++;
    RecordsA11yAction *record = records_writer_start(&access_writer, records_kind_a11y_action, 0);
    if (record == 0) {
        return false;
    }
    record->node = identity;
    record->action = step->action;
    record->argument = step->argument;
    JuiBytes bytes = {access_buffer, records_writer_finish(&access_writer)};
    return session_apply(bytes) == jui_apply_ok;
}
