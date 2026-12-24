#include "context.h"
#include "core/frame/panels.h"

#include <string.h>

enum { component_shift = 32, heading_gaps = 2 };

_Static_assert(jui_mark_words * jui_mark_bits == jui_frame_node_cap, "one disabled mark per frame node");

uint32_t sdk_child_count(SdkNode node) {
    return context_node(node) ? context_engine()->frame.count[node] : 0;
}

SdkNode sdk_child(SdkNode node, uint32_t index) {
    if (!context_node(node) || index >= context_engine()->frame.count[node]) {
        return sdk_node_none;
    }
    return context_engine()->frame.first[node] + index;
}

uint32_t sdk_kind(SdkNode node) {
    const JuiEngine *engine = context_engine();
    uint32_t row = context_node(node) ? engine->frame.row[node] : jui_row_none;
    bool own = jui_component_catalog(&engine->tables, row) == engine->call_catalog;
    return own ? jui_component_kind(&engine->tables, row) : jui_row_none;
}

int32_t sdk_number(SdkNode node, uint32_t slot) {
    return jui_expr_integer(context_eval(node, slot));
}

int64_t sdk_number_wide(SdkNode node, uint32_t slot) {
    return jui_expr_whole(context_eval(node, slot));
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

static uint32_t bound_list(SdkNode node) {
    JuiEngine *engine = context_engine();
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return jui_data_none;
    }
    return jui_data_find(&engine->data, engine->frame.context[node], path);
}

uint32_t sdk_data_count(SdkNode node) {
    return context_node(node) ? jui_data_count(&context_engine()->data, bound_list(node)) : 0;
}

int32_t sdk_data_value(SdkNode node, uint32_t index) {
    if (!context_node(node)) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t item = jui_data_item(&engine->data, bound_list(node), index);
    JuiValue value;
    memset(&value, 0, sizeof value);
    value.type = jui_data_kind(&engine->data, item) == jui_kind_number ? jui_type_number : jui_type_absent;
    value.number = jui_data_number(&engine->data, item);
    return jui_expr_integer(value);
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

void jui_frame_hide(JuiFrame *frame, uint32_t node) {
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

static bool marked(const uint32_t *words, uint32_t node) {
    return (words[node / jui_mark_bits] >> (node % jui_mark_bits) & 1) != 0;
}

static void mark(uint32_t *words, uint32_t node) {
    words[node / jui_mark_bits] |= (uint32_t)1 << (node % jui_mark_bits);
}

bool jui_frame_disabled(const JuiFrame *frame, uint32_t node) {
    for (uint32_t walked = node; walked < frame->nodes; walked = frame->parent[walked]) {
        if (marked(frame->marks.disabled, walked)) {
            return true;
        }
    }
    return false;
}

bool jui_frame_unavailable(const JuiFrame *frame, uint32_t node) {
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

SdkNode sdk_opener(SdkNode node, uint32_t opens) {
    JuiMarks *marks = &context_engine()->frame.marks;
    uint32_t anchor = sdk_child(node, 0);
    while (anchor != sdk_node_none && !marked(marks->opening, anchor)) {
        mark(opens == sdk_opens_menu ? marks->menus : marks->panels, anchor);
        anchor = sdk_child_count(anchor) == 1 ? sdk_child(anchor, 0) : sdk_node_none;
    }
    return anchor;
}

uint32_t sdk_opens(SdkNode node) {
    JuiMarks *marks = &context_engine()->frame.marks;
    if (!context_node(node)) {
        return sdk_opens_nothing;
    }
    uint32_t panel = marked(marks->panels, node) ? sdk_opens_panel : sdk_opens_nothing;
    uint32_t opens = marked(marks->menus, node) ? sdk_opens_menu : panel;
    if (opens != sdk_opens_nothing) {
        mark(marks->opening, node);
    }
    return opens;
}

void sdk_hide(SdkNode child) {
    if (context_node(child)) {
        JuiFrame *frame = &context_engine()->frame;
        jui_frame_hide(frame, child);
        frame->unmounted[child / jui_frame_hidden_bits] |= (uint32_t)1 << (child % jui_frame_hidden_bits);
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

static bool as_wide_as_its_parent(const JuiFrame *frame, uint32_t node) {
    uint32_t parent = frame->parent[node];
    return parent < node && sdk_width(frame->max[parent]) == sdk_width(frame->max[node]);
}

uint32_t sdk_heading_space(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiFrame *frame = &context_engine()->frame;
    uint32_t top = node;
    while (as_wide_as_its_parent(frame, top) && frame->first[frame->parent[top]] == top) {
        top = frame->parent[top];
    }
    return as_wide_as_its_parent(frame, top) ? sdk_token(sdk_token_gap) * heading_gaps : 0;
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
