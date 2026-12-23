#include "context.h"

#include "core/frame/refuse.h"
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
        jui_frame_refuse(frame, jui_limit_elements, jui_a11y_row_cap, node);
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
        kept->flags |= context_keep_name(kept->node, slot, &kept->text_offset, &kept->text_length);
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
