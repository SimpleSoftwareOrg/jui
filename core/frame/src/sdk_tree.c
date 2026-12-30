#include "context.h"
#include "core/frame/panels.h"
#include "core/frame/window.h"

#include <string.h>

enum {
    component_shift = 32,
    heading_gaps = 2,
    basic_text_field = 7,
    basic_slider = 11,
    basic_date_time = 12,
    basic_choice_picker = 13,
    basic_date_label_slot = 5
};

_Static_assert(jui_mark_words * jui_mark_bits == jui_frame_node_cap, "one disabled mark per frame node");

__attribute__((noinline)) static bool marked(const uint32_t *words, uint32_t node) {
    return (words[node / jui_mark_bits] >> (node % jui_mark_bits) & 1) != 0;
}

__attribute__((noinline)) static void mark(uint32_t *words, uint32_t node) {
    words[node / jui_mark_bits] |= (uint32_t)1 << (node % jui_mark_bits);
}

bool jui_frame_is_pane(const JuiFrame *frame, uint32_t node) {
    return frame->marks.pane_count != 0 && node < frame->nodes && marked(frame->marks.panes, node);
}

__attribute__((minsize)) uint32_t jui_frame_host(const JuiFrame *frame, uint32_t node) {
    if (jui_frame_is_pane(frame, node)) {
        return frame->parent[node];
    }
    uint32_t pane = node < frame->nodes ? frame->parent[node] : jui_row_none;
    bool face = jui_frame_is_pane(frame, pane) && frame->row[pane] == frame->row[node];
    return face ? frame->parent[pane] : node;
}

__attribute__((minsize)) bool jui_frame_faced(const JuiFrame *frame, uint32_t pane) {
    return frame->count[pane] != 0 && frame->row[frame->first[pane]] == frame->row[pane];
}

void jui_frame_mark_pane(JuiFrame *frame, uint32_t node) {
    mark(frame->marks.panes, node);
    mark(frame->marks.holders, frame->parent[node]);
    frame->marks.pane_count++;
}

uint32_t jui_frame_pane_of(const JuiFrame *frame, uint32_t node) {
    if (frame->marks.pane_count == 0 || !marked(frame->marks.holders, node)) {
        return jui_row_none;
    }
    uint32_t first = frame->first[node];
    return marked(frame->marks.panes, first) ? first : first + 1;
}

uint32_t sdk_child_count(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiFrame *frame = &context_engine()->frame;
    uint32_t pane = jui_frame_pane_of(frame, node);
    return frame->count[node] + (pane != jui_row_none ? frame->count[pane] - 1 : 0);
}

static SdkNode held_child(const JuiFrame *frame, SdkNode node, uint32_t index) {
    uint32_t pane = jui_frame_pane_of(frame, node);
    uint32_t inside = frame->count[pane];
    uint32_t child = frame->first[node] + index;
    if (index >= frame->count[node] + inside - 1) {
        return sdk_node_none;
    }
    if (child < pane) {
        return child;
    }
    return child - pane < inside ? frame->first[pane] + child - pane : child - inside + 1;
}

SdkNode sdk_child(SdkNode node, uint32_t index) {
    if (!context_node(node)) {
        return sdk_node_none;
    }
    const JuiFrame *frame = &context_engine()->frame;
    if (frame->marks.pane_count != 0 && marked(frame->marks.holders, node)) {
        return held_child(frame, node, index);
    }
    return index < frame->count[node] ? frame->first[node] + index : sdk_node_none;
}

uint32_t sdk_kind(SdkNode node) {
    const JuiEngine *engine = context_engine();
    uint32_t row = context_node(node) ? engine->frame.row[node] : jui_row_none;
    bool own = jui_component_catalog(&engine->tables, row) == engine->call_catalog;
    return own ? jui_component_kind(&engine->tables, row) : jui_row_none;
}

int32_t sdk_number(SdkNode node, uint32_t slot) {
    JuiValue value;
    context_eval(node, slot, &value);
    return jui_expr_integer_raw(&value);
}

int64_t sdk_number_wide(SdkNode node, uint32_t slot) {
    JuiValue value;
    context_eval(node, slot, &value);
    return jui_expr_whole_raw(&value);
}

uint64_t sdk_identity(SdkNode node) {
    const JuiEngine *engine = context_engine();
    if (!context_node(node)) {
        return UINT64_MAX;
    }
    return (uint64_t)jui_component_slot_id(&engine->tables, engine->frame.row[node]) << component_shift | engine->frame.item[node];
}

uint32_t sdk_content_revision(void) {
    return context_engine()->content_revision;
}

uint32_t sdk_data_count(SdkNode node) {
    return context_node(node) ? jui_data_count(&context_engine()->data, jui_frame_list_of(context_engine(), node)) : 0;
}

int32_t sdk_data_value(SdkNode node, uint32_t index) {
    if (!context_node(node)) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t item = jui_data_item(&engine->data, jui_frame_list_of(engine, node), index);
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = jui_data_kind(&engine->data, item) == jui_kind_number ? jui_type_number : jui_type_absent;
    value.number = jui_data_number(&engine->data, item);
    return jui_expr_integer_raw(&value);
}

bool jui_frame_hidden(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && (frame->hidden[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

uint32_t jui_frame_find(const JuiFrame *frame, uint32_t row, uint32_t item) {
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (frame->row[node] == row && frame->item[node] == item) {
            return node;
        }
    }
    return jui_row_none;
}

uint32_t jui_frame_first_shown(const JuiFrame *frame, uint32_t node) {
    uint32_t child = frame->first[node];
    uint32_t end = child + frame->count[node];
    while (child + 1 < end && jui_frame_hidden(frame, child)) {
        child++;
    }
    return child;
}

__attribute__((noinline)) void jui_frame_hide(JuiFrame *frame, uint32_t node) {
    if (node < frame->nodes) {
        frame->hidden[node / jui_frame_hidden_bits] |= (uint32_t)1 << (node % jui_frame_hidden_bits);
    }
}

void jui_frame_leave_out(JuiFrame *frame, uint32_t node) {
    jui_frame_hide(frame, node);
    if (node < frame->nodes) {
        frame->left_out[node / jui_frame_hidden_bits] |= (uint32_t)1 << (node % jui_frame_hidden_bits);
    }
}

bool jui_frame_left_out(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && (frame->left_out[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

__attribute__((noinline)) bool jui_frame_disabled(const JuiFrame *frame, uint32_t node) {
    for (uint32_t walked = node; walked < frame->nodes; walked = frame->parent[walked]) {
        if (marked(frame->marks.disabled, walked)) {
            return true;
        }
    }
    return false;
}

__attribute__((minsize)) bool jui_frame_unavailable(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].node == node && (frame->a11y[i].flags & sdk_a11y_disabled) != 0) {
            return true;
        }
    }
    return jui_frame_disabled(frame, node);
}

void sdk_disable(SdkNode node) {
    if (context_node(node)) {
        mark(context_engine()->frame.marks.disabled, node);
    }
}

uint32_t sdk_disabled(SdkNode node) {
    return context_node(node) && jui_frame_disabled(&context_engine()->frame, node) ? 1 : 0;
}

bool jui_frame_opening(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && marked(frame->marks.opening, node);
}

__attribute__((minsize)) SdkNode sdk_opener(SdkNode node, uint32_t opens) {
    JuiMarks *marks = &context_engine()->frame.marks;
    uint32_t anchor = sdk_child(node, 0);
    while (anchor != sdk_node_none && !marked(marks->opening, anchor)) {
        mark(marks->anchors, anchor);
        if (opens == sdk_opens_menu) {
            mark(marks->menus, anchor);
        }
        anchor = sdk_child_count(anchor) == 1 ? sdk_child(anchor, 0) : sdk_node_none;
    }
    return anchor;
}

uint32_t sdk_opens(SdkNode node) {
    JuiMarks *marks = &context_engine()->frame.marks;
    if (!context_node(node) || !marked(marks->anchors, node)) {
        return sdk_opens_nothing;
    }
    mark(marks->opening, node);
    return marked(marks->menus, node) ? sdk_opens_menu : sdk_opens_panel;
}

__attribute__((minsize)) void jui_frame_hide_unmounted(JuiFrame *frame, uint32_t node) {
    if (node < frame->nodes && !jui_frame_hidden(frame, node)) {
        jui_frame_hide(frame, node);
        mark(frame->unmounted, node);
    }
}

__attribute__((minsize)) void jui_frame_hide_below(JuiFrame *frame, uint32_t node) {
    if (marked(frame->unmounted, frame->parent[node])) {
        jui_frame_hide_unmounted(frame, node);
    } else {
        jui_frame_hide(frame, node);
    }
}

__attribute__((minsize)) static void show_range(JuiFrame *frame, uint32_t node) {
    uint32_t first = frame->first[node];
    for (uint32_t child = first; child < first + frame->count[node]; child++) {
        uint32_t word = child / jui_frame_hidden_bits;
        uint32_t mask = frame->unmounted[word] & (uint32_t)1 << (child % jui_frame_hidden_bits);
        frame->hidden[word] &= ~mask;
        frame->unmounted[word] &= ~mask;
    }
}

__attribute__((minsize)) void jui_frame_show_children(JuiFrame *frame, uint32_t node) {
    if (jui_frame_is_pane(frame, node)) {
        return;
    }
    show_range(frame, node);
    uint32_t pane = jui_frame_pane_of(frame, node);
    if (pane != jui_row_none) {
        show_range(frame, pane);
    }
}

void sdk_hide(SdkNode child) {
    if (context_node(child)) {
        jui_frame_hide_unmounted(&context_engine()->frame, child);
    }
}

uint32_t sdk_room(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiFrame *frame = &context_engine()->frame;
    return sdk_width(frame->max[node]) - (node == frame->current ? frame->beside : 0);
}

void sdk_edge(SdkNode node) {
    if (context_node(node)) {
        context_engine()->frame.again[node] |= jui_round_edge;
    }
}

static uint32_t basic_label_slot(uint32_t kind) {
    if (kind == basic_date_time) {
        return basic_date_label_slot;
    }
    uint32_t first = 1u << basic_text_field | 1u << basic_slider | 1u << basic_choice_picker;
    return kind <= basic_choice_picker && (first >> kind & 1) != 0 ? 0 : sdk_slot_count;
}

uint32_t sdk_label_space(SdkNode node) {
    const JuiEngine *engine = context_engine();
    uint32_t row = context_node(node) ? engine->frame.row[node] : jui_row_none;
    if (jui_component_catalog(&engine->tables, row) != jui_catalog_basic) {
        return 0;
    }
    uint32_t slot = basic_label_slot(jui_component_kind(&engine->tables, row));
    return slot < sdk_slot_count && context_text(node, slot).length != 0
               ? sdk_token(sdk_token_line_height_caption) + sdk_token(sdk_token_gap)
               : 0;
}

uint32_t sdk_heading_space(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    const JuiFrame *frame = &engine->frame;
    uint32_t bar = jui_scroll_bar_room(engine);
    for (uint32_t top = node; frame->parent[top] < top; top = frame->parent[top]) {
        uint32_t parent = frame->parent[top];
        uint32_t wide = sdk_width(frame->max[parent]);
        uint32_t room = (frame->again[parent] & jui_round_narrow) != 0 ? bar : 0;
        if ((wide > room ? wide - room : 0) != sdk_width(frame->max[top])) {
            return 0;
        }
        if (frame->first[parent] != top || frame->shift[parent] != 0) {
            return sdk_token(sdk_token_gap) * heading_gaps;
        }
    }
    return 0;
}

static uint32_t node_of_row(const JuiFrame *frame, uint32_t row) {
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (frame->row[node] == row) {
            return node;
        }
    }
    return sdk_node_none;
}

SdkNode sdk_node_named(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return sdk_node_none;
    }
    JuiEngine *engine = context_engine();
    uint32_t surface = jui_component_surface(&engine->tables, engine->frame.row[node]);
    uint32_t row = jui_component_named(&engine->tables, surface, jui_bytes_hash(context_text(node, slot)));
    return row != jui_row_none ? node_of_row(&engine->frame, row) : sdk_node_none;
}
