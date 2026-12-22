#include "context.h"

#include <string.h>

enum { row_shift = 32 };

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

uint64_t sdk_identity(SdkNode node) {
    const JuiFrame *frame = &context_engine()->frame;
    return context_node(node) ? (uint64_t)frame->row[node] << row_shift | frame->item[node] : UINT64_MAX;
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

static uint32_t item_state_of(const JuiItemStates *states, uint32_t row, uint32_t item) {
    for (uint32_t i = 0; i < states->count; i++) {
        if (states->items[i].row == row && states->items[i].item == item) {
            return i;
        }
    }
    return jui_item_state_cap;
}

static void add_item_state(JuiEngine *engine, uint32_t row, uint32_t item, uint32_t value) {
    JuiItemStates *states = &engine->item_states;
    if (states->count == jui_item_state_cap) {
        states->dropped++;
        engine->frame.refused++;
        return;
    }
    JuiItemState state = {row, item, value};
    states->items[states->count] = state;
    states->count++;
}

static void set_item_state(JuiEngine *engine, uint32_t row, uint32_t item, uint32_t value) {
    JuiItemStates *states = &engine->item_states;
    uint32_t index = item_state_of(states, row, item);
    if (index < jui_item_state_cap && value == 0) {
        states->count--;
        states->items[index] = states->items[states->count];
    } else if (index < jui_item_state_cap) {
        states->items[index].value = value;
    } else if (value != 0) {
        add_item_state(engine, row, item, value);
    }
}

static const uint32_t anchor_bit = 2147483648u;

static uint32_t keyed_state(SdkNode node, uint32_t item) {
    const JuiEngine *engine = context_engine();
    uint32_t index = item_state_of(&engine->item_states, engine->frame.row[node], item);
    return index < jui_item_state_cap ? engine->item_states.items[index].value : 0;
}

static const uint32_t local_flag_bit = 1073741824u;

uint32_t context_local_flags(uint32_t node) {
    const JuiEngine *engine = context_engine();
    return engine->item_states.count == 0 ? 0 : keyed_state(node, engine->frame.item[node] ^ local_flag_bit);
}

void context_set_local_flag(uint32_t node, uint32_t slot, bool value) {
    JuiEngine *engine = context_engine();
    uint32_t mask = (uint32_t)1 << slot;
    uint32_t flags = context_local_flags(node);
    set_item_state(engine, engine->frame.row[node], engine->frame.item[node] ^ local_flag_bit, value ? flags | mask : flags & ~mask);
}

uint32_t sdk_state(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    uint32_t item = engine->frame.item[node];
    return item == jui_row_none ? jui_component_state(&engine->tables, engine->frame.row[node]) : keyed_state(node, item);
}

void sdk_set_state(SdkNode node, uint32_t value) {
    if (!context_node(node)) {
        return;
    }
    JuiEngine *engine = context_engine();
    uint32_t row = engine->frame.row[node];
    if (engine->frame.item[node] == jui_row_none) {
        jui_component_set_state(&engine->tables, row, value);
    } else {
        set_item_state(engine, row, engine->frame.item[node], value);
    }
}

uint32_t sdk_anchor(SdkNode node) {
    return context_node(node) ? keyed_state(node, context_engine()->frame.item[node] ^ anchor_bit) : 0;
}

void jui_frame_item_states_forget(JuiEngine *engine, uint32_t surface) {
    JuiItemStates *states = &engine->item_states;
    uint32_t i = 0;
    while (i < states->count) {
        if (jui_component_surface(&engine->tables, states->items[i].row) == surface) {
            states->count--;
            states->items[i] = states->items[states->count];
        } else {
            i++;
        }
    }
}

void sdk_set_anchor(SdkNode node, uint32_t value) {
    if (context_node(node)) {
        JuiEngine *engine = context_engine();
        set_item_state(engine, engine->frame.row[node], engine->frame.item[node] ^ anchor_bit, value);
    }
}

bool jui_frame_hidden(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && (frame->hidden[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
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

bool jui_frame_disabled(const JuiFrame *frame, uint32_t node) {
    for (uint32_t walked = node; walked < frame->nodes; walked = frame->parent[walked]) {
        if ((frame->marks.disabled[walked / jui_mark_bits] >> (walked % jui_mark_bits) & 1) != 0) {
            return true;
        }
    }
    return false;
}

void sdk_disable(SdkNode node) {
    if (context_node(node)) {
        context_engine()->frame.marks.disabled[node / jui_mark_bits] |= (uint32_t)1 << (node % jui_mark_bits);
    }
}

uint32_t sdk_disabled(SdkNode node) {
    return context_node(node) && jui_frame_disabled(&context_engine()->frame, node) ? 1 : 0;
}

void sdk_hide(SdkNode child) {
    if (context_node(child)) {
        JuiFrame *frame = &context_engine()->frame;
        jui_frame_hide(frame, child);
        frame->unmounted[child / jui_frame_hidden_bits] |= (uint32_t)1 << (child % jui_frame_hidden_bits);
    }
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
    uint32_t row = jui_component_named(&engine->tables, surface, jui_tables_hash(context_text(node, slot)));
    return row != jui_row_none ? node_of_row(&engine->frame, row) : sdk_node_none;
}
