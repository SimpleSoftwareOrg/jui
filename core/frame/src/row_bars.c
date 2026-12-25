#include <string.h>

#include "context.h"
#include "core/frame/refuse.h"
#include "core/frame/scroll.h"

JuiScroll *jui_frame_rows(JuiFrame *frame, uint32_t index) {
    return &frame->scrolls[jui_scroll_cap - 1 - index];
}

uint32_t jui_frame_bars(const JuiFrame *frame) {
    return frame->scroll_count + frame->rows_count;
}

const JuiScroll *jui_frame_bar(const JuiFrame *frame, uint32_t index) {
    bool own = index < frame->scroll_count;
    return &frame->scrolls[own ? index : jui_scroll_cap - 1 - (index - frame->scroll_count)];
}

uint32_t sdk_scroll_room(void) {
    return jui_scroll_bar_room(context_engine());
}

const JuiScroll *jui_frame_rows_at(const JuiFrame *frame, JuiPlace place, uint32_t axis) {
    for (uint32_t i = 0; i < frame->rows_count; i++) {
        const JuiScroll *rows = &frame->scrolls[jui_scroll_cap - 1 - i];
        if (rows->axis == axis && jui_frame_stands(frame, rows->node, place)) {
            return rows;
        }
    }
    return 0;
}

void jui_frame_told_rows(const JuiFrame *frame, uint32_t node, JuiToldRows *told) {
    memset(told, 0, sizeof *told);
    for (uint32_t i = 0; i < frame->a11y_rows.count; i++) {
        const JuiA11yRow *entry = &frame->a11y_rows.rows[i];
        uint32_t index = entry->node == node && entry->column == 0 ? entry->down[0] : 0;
        if (index == 0) {
            continue;
        }
        bool heard = (entry->flags & sdk_a11y_hidden) == 0;
        told->top = told->top == 0 ? index : told->top;
        told->first = heard && told->first == 0 ? index : told->first;
        told->last = heard ? index : told->last;
        told->bottom = index;
        told->total = entry->down[1];
    }
}

static JuiScroll *next_rows(JuiFrame *frame, uint32_t node) {
    if (frame->scroll_count + frame->rows_count >= jui_scroll_cap) {
        jui_frame_refuse(frame, jui_limit_scrolls, jui_scroll_cap, node);
        return 0;
    }
    frame->rows_count++;
    return jui_frame_rows(frame, frame->rows_count - 1);
}

void sdk_scroll_rows(SdkNode node, SdkPoint point, SdkSize size, const SdkRows *rows) {
    if (!context_node(node) || rows->shown == 0 || rows->count <= rows->shown || sdk_height(size) < rows->shown) {
        return;
    }
    JuiScroll *scroll = next_rows(&context_engine()->frame, node);
    if (scroll == 0) {
        return;
    }
    uint32_t row = sdk_height(size) / rows->shown;
    uint32_t last = context_min(rows->count - rows->shown, (UINT32_MAX - sdk_height(size)) / row);
    uint32_t offset = context_min(rows->first, last) * row;
    uint32_t content = sdk_height(size) + last * row;
    *scroll = (JuiScroll){.node = node, .rect = {point, size}, .content = content, .offset = offset, .axis = sdk_axis_vertical, .row = row};
}

void sdk_scroll_across(SdkNode node, SdkPoint point, SdkSize size, const SdkRows *places) {
    if (!context_node(node) || places->shown == 0 || places->count <= places->shown) {
        return;
    }
    JuiScroll *scroll = next_rows(&context_engine()->frame, node);
    if (scroll == 0) {
        return;
    }
    uint32_t limit = places->count - places->shown;
    uint32_t offset = context_min(places->first, limit);
    *scroll = (JuiScroll){.node = node, .rect = {point, size}, .content = sdk_width(size) + limit, .offset = offset, .axis = sdk_axis_horizontal, .row = 1};
}
