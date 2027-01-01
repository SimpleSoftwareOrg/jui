#include "context.h"

#include "core/frame/refuse.h"
#include "core/frame/scroll.h"
#include "rt/conv.h"
#include <string.h>

_Static_assert(jui_frame_text_bytes < jui_name_unread && (uint32_t)jui_name_unread <= UINT16_MAX, "a row's text length holds the whole frame text");
_Static_assert(jui_frame_node_cap <= UINT16_MAX, "a row holds every node");
_Static_assert(records_cap_component < UINT16_MAX, "a row holds the place and the number of every column");
_Static_assert(sdk_role_log <= UINT8_MAX, "a row holds every role");

__attribute__((noinline)) static JuiA11yRow *row_entry(uint32_t entry) {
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

__attribute__((noinline)) static bool row_unseen(const JuiFrame *frame, const JuiA11yRow *entry) {
    return entry->size != 0 && jui_frame_unseen(frame, entry->node, (JuiRect){entry->point, entry->size});
}

static uint32_t unseen_row(const JuiFrame *frame) {
    uint32_t index = frame->a11y_rows.unseen > 0 ? frame->a11y_rows.count : 0;
    while (index > 0 && !row_unseen(frame, &frame->a11y_rows.rows[index - 1])) {
        index--;
    }
    return index > 0 ? index - 1 : jui_a11y_row_cap;
}

static uint32_t row_of_others(const JuiFrame *frame, uint32_t node) {
    uint32_t index = frame->a11y_rows.count;
    while (index > 0 && frame->a11y_rows.rows[index - 1].node == node) {
        index--;
    }
    return index > 0 ? index - 1 : jui_a11y_row_cap;
}

static uint32_t row_to_leave(const JuiEngine *engine, uint32_t node) {
    uint32_t index = unseen_row(&engine->frame);
    bool focused = jui_frame_stands(&engine->frame, node, (JuiPlace){engine->focus.row, engine->focus.item});
    return index >= jui_a11y_row_cap && focused ? row_of_others(&engine->frame, node) : index;
}

__attribute__((noinline)) static bool row_room(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    JuiA11yRows *kept = &frame->a11y_rows;
    if (kept->count < jui_a11y_row_cap) {
        return true;
    }
    uint32_t index = row_to_leave(engine, node);
    if (index < jui_a11y_row_cap && row_unseen(frame, &kept->rows[index])) {
        kept->unseen--;
    } else {
        jui_frame_refuse(frame, jui_limit_parts, jui_a11y_row_cap, node);
    }
    if (index < jui_a11y_row_cap) {
        kept->count--;
        memmove(&kept->rows[index], &kept->rows[index + 1], (kept->count - index) * sizeof kept->rows[0]);
    }
    return index < jui_a11y_row_cap;
}

uint32_t sdk_a11y_row(SdkNode node, uint32_t row, uint32_t column, uint32_t role) {
    if (!context_node(node)) {
        return sdk_node_none;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (!row_room(context_engine(), node)) {
        return sdk_node_none;
    }
    JuiA11yRow *entry = &frame->a11y_rows.rows[frame->a11y_rows.count];
    memset(entry, 0, sizeof *entry);
    entry->node = conv_low_u16(node);
    entry->row = row;
    entry->column = conv_at_most_u16(column);
    entry->role = conv_low_u8(role);
    entry->text_offset = frame->text_used;
    return frame->a11y_rows.count++;
}

void sdk_a11y_row_box(uint32_t entry, SdkPoint point, SdkSize size) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept == 0) {
        return;
    }
    kept->point = point;
    kept->size = size;
    JuiA11yRows *rows = &context_engine()->frame.a11y_rows;
    if (row_unseen(&context_engine()->frame, kept)) {
        bool full = rows->unseen >= jui_a11y_row_unseen_cap && entry + 1 == rows->count;
        rows->count -= full ? 1 : 0;
        rows->unseen += full ? 0 : 1;
    }
}

void sdk_a11y_row_text(uint32_t entry, uint32_t slot) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0) {
        uint32_t length = 0;
        kept->flags |= context_keep_name(kept->node, slot, &kept->text_offset, &length);
        kept->text_length = conv_at_most_u16(length);
    }
}

void sdk_a11y_row_position(uint32_t entry, uint32_t axis, uint32_t index, uint32_t count) {
    JuiA11yRow *kept = row_entry(entry);
    if (kept != 0 && axis == sdk_axis_horizontal) {
        kept->across[0] = conv_at_most_u16(index);
        kept->across[1] = conv_at_most_u16(count);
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
        kept->level = conv_at_most_u8(level);
    }
}
