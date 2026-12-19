#include "context.h"

#include <string.h>

static JuiA11yRow *row_entry(uint32_t entry) {
    JuiEngine *engine = context_engine();
    if (engine == 0 || entry >= engine->frame.a11y_rows.count) {
        return 0;
    }
    return &engine->frame.a11y_rows.rows[entry];
}

uint32_t sdk_a11y_row(SdkNode node, uint32_t row, uint32_t column, uint32_t role, SdkPoint point, SdkSize size) {
    if (!context_node(node)) {
        return sdk_node_none;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->a11y_rows.count >= jui_a11y_row_cap) {
        frame->refused++;
        return sdk_node_none;
    }
    JuiA11yRow *entry = &frame->a11y_rows.rows[frame->a11y_rows.count];
    memset(entry, 0, sizeof *entry);
    entry->node = node;
    entry->row = row;
    entry->column = column;
    entry->role = role;
    entry->point = point;
    entry->size = size;
    entry->text_offset = frame->text_used;
    return frame->a11y_rows.count++;
}

void sdk_a11y_row_text(uint32_t entry, uint32_t slot) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        kept->text_offset = context_keep_text(context_text(kept->node, slot));
        kept->text_length = context_engine()->frame.text_used - kept->text_offset;
    }
}

void sdk_a11y_row_position(uint32_t entry, uint32_t row_index, uint32_t row_count, uint32_t column_index, uint32_t column_count) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        uint32_t position[jui_a11y_row_positions] = {row_index, row_count, column_index, column_count};
        memcpy(kept->position, position, sizeof position);
    }
}

void sdk_a11y_row_state(uint32_t entry, uint32_t flags) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        kept->flags |= flags;
    }
}
