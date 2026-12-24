#include "context.h"

#include "core/frame/refuse.h"
#include <string.h>

_Static_assert(jui_frame_text_bytes < jui_name_unread && (uint32_t)jui_name_unread <= UINT16_MAX, "a row's text length holds the whole frame text");
_Static_assert(jui_frame_node_cap <= UINT16_MAX, "a row holds every node");
_Static_assert(records_cap_component < UINT16_MAX, "a row holds the place and the number of every column");
_Static_assert(sdk_role_log <= UINT8_MAX, "a row holds every role");

static JuiA11yRow *row_entry(uint32_t entry) {
    JuiEngine *engine = context_engine();
    if (engine == 0 || entry >= engine->frame.a11y_rows.count) {
        return 0;
    }
    return &engine->frame.a11y_rows.rows[entry];
}

uint32_t sdk_a11y_row_from(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    return jui_frame_stands(&engine->frame, node, engine->drag.moved) ? engine->drag.told : 0;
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
    entry->node = node & UINT16_MAX;
    entry->row = row;
    entry->column = column & UINT16_MAX;
    entry->role = role & UINT8_MAX;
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
        uint32_t length = 0;
        kept->flags |= context_keep_name(kept->node, slot, &kept->text_offset, &length);
        kept->text_length = length & UINT16_MAX;
    }
}

void sdk_a11y_row_position(uint32_t entry, uint32_t axis, uint32_t index, uint32_t count) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0 && axis == sdk_axis_horizontal) {
        kept->across[0] = index & UINT16_MAX;
        kept->across[1] = count & UINT16_MAX;
    } else if (kept != 0) {
        kept->down[0] = index;
        kept->down[1] = count;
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
        kept->level = context_min(level, UINT8_MAX) & UINT8_MAX;
    }
}
