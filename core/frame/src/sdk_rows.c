#include "context.h"

#include <string.h>

enum {
    column_position = 2,
    level_position = 4
};

static JuiA11yRow *row_entry(uint32_t entry) {
    JuiEngine *engine = context_engine();
    if (engine == 0 || entry >= engine->frame.a11y_rows.count) {
        return 0;
    }
    return &engine->frame.a11y_rows.rows[entry];
}

uint32_t sdk_a11y_row(SdkNode node, uint32_t row, uint32_t column, uint32_t role) {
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
    entry->text_offset = frame->text_used;
    return frame->a11y_rows.count++;
}

void sdk_a11y_row_box(uint32_t entry, SdkPoint point, SdkSize size) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        kept->point = point;
        kept->size = size;
    }
}

void sdk_a11y_row_text(uint32_t entry, uint32_t slot) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        JuiBytes text = context_text(kept->node, slot);
        kept->text_offset = context_share_text(text);
        kept->text_length = context_engine()->frame.text_used - kept->text_offset;
        kept->flags |= kept->text_length < text.length ? sdk_a11y_shortened : 0;
    }
}

void sdk_a11y_row_position(uint32_t entry, uint32_t axis, uint32_t index, uint32_t count) {
    JuiA11yRow *kept = row_entry(entry);
    uint32_t first = axis == sdk_axis_horizontal ? column_position : 0;
    if (kept != 0) {
        kept->position[first] = index;
        kept->position[first + 1] = count;
    }
}

void sdk_a11y_row_state(uint32_t entry, uint32_t flags) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        kept->flags |= flags;
    }
}

void sdk_a11y_row_level(uint32_t entry, uint32_t level) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        kept->position[level_position] = level;
    }
}
