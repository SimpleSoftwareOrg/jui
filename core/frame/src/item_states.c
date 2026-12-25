#include "context.h"
#include "core/frame/scroll.h"

static const uint32_t anchor_bit = 2147483648u;
static const uint32_t local_flag_bit = 1073741824u;
static const uint32_t scroll_bit = 536870912u;
static const uint32_t mark_bit = 268435456u;
static const JuiAnchor flags_mark = {0, 0, UINT32_MAX, 0};

static bool on_page(const JuiFrame *frame, const JuiItemState *state) {
    bool found = false;
    for (uint32_t node = 0; node < frame->nodes && !found; node++) {
        uint32_t bits = frame->item[node] ^ state->item;
        bool own = bits == 0 || bits == anchor_bit || bits == local_flag_bit || bits == scroll_bit || bits == mark_bit;
        found = frame->row[node] == state->row && own;
    }
    return found;
}

static void make_room(JuiEngine *engine) {
    for (uint32_t i = 0; i < jui_item_state_cap; i++) {
        if (!on_page(&engine->frame, &engine->item_states.items[i])) {
            context_state_drop(&engine->item_states, i);
            return;
        }
    }
}

static uint32_t added(JuiEngine *engine) {
    JuiItemStates *states = &engine->item_states;
    if (states->count == jui_item_state_cap) {
        make_room(engine);
    }
    if (states->count == jui_item_state_cap) {
        states->dropped++;
        engine->frame.refused++;
        return jui_item_state_cap;
    }
    states->count++;
    return states->count - 1;
}

static void keep_with(JuiEngine *engine, const JuiItemState *state, JuiAnchor anchor) {
    JuiItemStates *states = &engine->item_states;
    uint32_t index = context_state_index(states, (JuiPlace){state->row, state->item});
    bool empty = (state->value | anchor.index | anchor.key | anchor.place | anchor.mean) == 0;
    if (empty && index < jui_item_state_cap) {
        context_state_drop(states, index);
    }
    index = !empty && index == jui_item_state_cap ? added(engine) : index;
    if (!empty && index < jui_item_state_cap) {
        states->items[index] = *state;
        states->anchors[index] = anchor;
    }
}

static void keep(JuiEngine *engine, const JuiItemState *state) {
    keep_with(engine, state, (JuiAnchor){0, 0, 0, 0});
}

static void keep_word(uint32_t node, uint32_t bit, uint32_t value) {
    JuiEngine *engine = context_engine();
    keep(engine, &(JuiItemState){engine->frame.row[node], engine->frame.item[node] ^ bit, value});
}

uint32_t jui_frame_scrolled(const JuiEngine *engine, uint32_t node) {
    return context_state_kept(engine, node, scroll_bit);
}

JuiAnchor jui_frame_anchor(const JuiEngine *engine, uint32_t node) {
    uint32_t index = context_state_index(&engine->item_states, (JuiPlace){engine->frame.row[node], engine->frame.item[node] ^ scroll_bit});
    return index < jui_item_state_cap ? engine->item_states.anchors[index] : (JuiAnchor){0, 0, 0, 0};
}

void jui_frame_keep_scroll(JuiEngine *engine, uint32_t node, uint32_t offset, const JuiAnchor *anchor) {
    keep_with(engine, &(JuiItemState){engine->frame.row[node], engine->frame.item[node] ^ scroll_bit, offset}, *anchor);
}

void jui_frame_scroll_to(JuiEngine *engine, uint32_t node, uint32_t offset) {
    JuiAnchor anchor = jui_frame_anchor(engine, node);
    jui_frame_keep_scroll(engine, node, offset, &anchor);
}

uint32_t context_local_flags(uint32_t node) {
    const JuiEngine *engine = context_engine();
    return engine->item_states.count == 0 ? 0 : context_state_kept(engine, node, local_flag_bit);
}

void context_set_local_flag(uint32_t node, uint32_t slot, bool value) {
    uint32_t mask = (uint32_t)1 << slot;
    uint32_t flags = context_local_flags(node);
    if (((flags & mask) != 0) != value) {
        JuiEngine *engine = context_engine();
        JuiItemState state = {engine->frame.row[node], engine->frame.item[node] ^ local_flag_bit, flags ^ mask};
        uint32_t index = context_state_index(&engine->item_states, (JuiPlace){state.row, state.item});
        JuiAnchor anchor = index < jui_item_state_cap ? engine->item_states.anchors[index] : flags_mark;
        keep_with(engine, &state, state.value != 0 ? anchor : (JuiAnchor){0, 0, 0, 0});
    }
}

void context_set_late(uint32_t node, uint32_t owner) {
    JuiEngine *engine = context_engine();
    const JuiFrame *frame = &engine->frame;
    uint32_t flags = context_local_flags(node) | (1u << context_flag_late);
    uint32_t key = owner != node ? jui_component_slot_id(&engine->tables, frame->row[owner]) + 1 : 0;
    JuiAnchor anchor = {0, key, flags_mark.place, owner != node ? frame->item[owner] : 0};
    keep_with(engine, &(JuiItemState){frame->row[node], frame->item[node] ^ local_flag_bit, flags}, anchor);
}

uint32_t sdk_state(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    bool item = engine->frame.item[node] != jui_row_none;
    return item ? context_state_kept(engine, node, 0) : jui_component_state(&engine->tables, engine->frame.row[node]);
}

static bool held_back(void) {
    return context_engine()->focus.keyboard == jui_focus_unseen;
}

void sdk_set_state(SdkNode node, uint32_t value) {
    if (!context_node(node) || held_back()) {
        return;
    }
    JuiEngine *engine = context_engine();
    if (engine->frame.item[node] == jui_row_none) {
        jui_component_set_state(&engine->tables, engine->frame.row[node], value);
    } else {
        keep_word(node, 0, value);
    }
}

uint32_t sdk_anchor(SdkNode node) {
    return context_node(node) ? context_state_kept(context_engine(), node, anchor_bit) : 0;
}

void sdk_set_anchor(SdkNode node, uint32_t value) {
    if (context_node(node)) {
        keep_word(node, anchor_bit, value);
    }
}

uint32_t sdk_mark(SdkNode node) {
    return context_node(node) ? context_state_kept(context_engine(), node, mark_bit) : 0;
}

void sdk_set_mark(SdkNode node, uint32_t value) {
    if (context_node(node) && !held_back()) {
        keep_word(node, mark_bit, value);
    }
}

void jui_frame_item_states_forget(JuiEngine *engine, uint32_t surface) {
    if (surface < jui_surface_cap) {
        engine->notices[surface].sent = false;
    }
    context_states_drop(engine, surface, jui_row_none);
}

void jui_frame_row_states_forget(JuiEngine *engine, uint32_t row) {
    context_states_drop(engine, jui_row_none, row);
}

static bool changed(const JuiItemStates *states, uint32_t index) {
    return states->anchors[index].place == flags_mark.place && (states->items[index].value & context_changed_flags) != 0;
}

static uint32_t dropped_change(JuiItemStates *states, uint32_t index) {
    states->items[index].value &= ~context_changed_flags;
    if (states->items[index].value == 0) {
        context_state_drop(states, index);
        return index;
    }
    return index + 1;
}

static bool on_surface(const JuiEngine *engine, uint32_t row, uint32_t surface) {
    return jui_component_surface(&engine->tables, row) == surface;
}

static void mark_owner(JuiEngine *engine, uint32_t slot_id, uint32_t item) {
    uint32_t row = jui_component_row(&engine->tables, slot_id);
    if (row == jui_row_none || !on_surface(engine, row, engine->surface)) {
        return;
    }
    JuiItemStates *states = &engine->item_states;
    JuiPlace place = {row, item ^ local_flag_bit};
    uint32_t index = context_state_index(states, place);
    if (index < jui_item_state_cap) {
        states->items[index].value |= 1u << context_flag_changed;
        return;
    }
    keep_with(engine, &(JuiItemState){place.row, place.item, 1u << context_flag_changed}, flags_mark);
}

static uint32_t judge_entry(JuiEngine *engine, uint32_t index) {
    JuiItemStates *states = &engine->item_states;
    JuiAnchor owner = states->anchors[index];
    states->items[index].value &= ~(1u << context_flag_late);
    if (owner.key == 0) {
        states->items[index].value |= 1u << context_flag_changed;
        return index + 1;
    }
    states->anchors[index] = flags_mark;
    uint32_t left = states->items[index].value;
    if (left == 0) {
        context_state_drop(states, index);
    }
    bool full = states->count == jui_item_state_cap;
    mark_owner(engine, owner.key - 1, owner.mean);
    return full ? 0 : (left == 0 ? index : index + 1);
}

void context_judge_anew(JuiEngine *engine) {
    JuiItemStates *states = &engine->item_states;
    uint32_t i = 0;
    while (i < states->count) {
        bool is_late = states->anchors[i].place == flags_mark.place && (states->items[i].value >> context_flag_late & 1) != 0;
        i = is_late && on_surface(engine, states->items[i].row, engine->surface) ? judge_entry(engine, i) : i + 1;
    }
    if (engine->surface < jui_surface_cap) {
        engine->notices[engine->surface].sent = true;
    }
}

void jui_frame_agent_wrote(JuiEngine *engine, uint32_t surface, JuiBytes path) {
    JuiItemStates *states = &engine->item_states;
    uint32_t i = 0;
    while (i < states->count) {
        uint32_t row = states->items[i].row;
        bool reads = changed(states, i) && on_surface(engine, row, surface) && jui_component_reads(&engine->tables, row, path);
        i = reads ? dropped_change(states, i) : i + 1;
    }
}

void jui_frame_moved_states_forget(JuiEngine *engine, uint32_t component, uint32_t surface) {
    uint32_t row = jui_component_row(&engine->tables, component);
    if (row != jui_row_none && !on_surface(engine, row, surface)) {
        jui_frame_row_states_forget(engine, row);
    }
    uint32_t i = 0;
    while (i < engine->item_states.count) {
        bool own = engine->item_states.items[i].row == row && changed(&engine->item_states, i);
        i = own ? dropped_change(&engine->item_states, i) : i + 1;
    }
}
