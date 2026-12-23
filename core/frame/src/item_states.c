#include "context.h"

#include <string.h>

static const uint32_t anchor_bit = 2147483648u;
static const uint32_t local_flag_bit = 1073741824u;
static const uint32_t scroll_bit = 536870912u;

static uint32_t index_of(const JuiItemStates *states, JuiPlace place) {
    for (uint32_t i = 0; i < states->count; i++) {
        if (states->items[i].row == place.row && states->items[i].item == place.item) {
            return i;
        }
    }
    return jui_item_state_cap;
}

static JuiItemState kept(const JuiEngine *engine, uint32_t node, uint32_t bit) {
    JuiPlace place = {engine->frame.row[node], engine->frame.item[node] ^ bit};
    uint32_t index = index_of(&engine->item_states, place);
    return index < jui_item_state_cap ? engine->item_states.items[index] : (JuiItemState){place.row, place.item, 0};
}

static void forget(JuiItemStates *states, uint32_t index) {
    states->count--;
    memmove(&states->items[index], &states->items[index + 1], (states->count - index) * sizeof states->items[0]);
}

static bool on_page(const JuiFrame *frame, const JuiItemState *state) {
    bool found = false;
    for (uint32_t node = 0; node < frame->nodes && !found; node++) {
        uint32_t bits = frame->item[node] ^ state->item;
        found = frame->row[node] == state->row && (bits == 0 || bits == anchor_bit || bits == local_flag_bit || bits == scroll_bit);
    }
    return found;
}

static void make_room(JuiEngine *engine) {
    for (uint32_t i = 0; i < jui_item_state_cap; i++) {
        if (!on_page(&engine->frame, &engine->item_states.items[i])) {
            forget(&engine->item_states, i);
            return;
        }
    }
}

static void add(JuiEngine *engine, const JuiItemState *state) {
    JuiItemStates *states = &engine->item_states;
    if (states->count == jui_item_state_cap) {
        make_room(engine);
    }
    if (states->count == jui_item_state_cap) {
        states->dropped++;
        engine->frame.refused++;
        return;
    }
    states->items[states->count] = *state;
    states->count++;
}

static void keep(JuiEngine *engine, const JuiItemState *state) {
    JuiItemStates *states = &engine->item_states;
    uint32_t index = index_of(states, (JuiPlace){state->row, state->item});
    if (index < jui_item_state_cap && state->value == 0) {
        forget(states, index);
    } else if (index < jui_item_state_cap) {
        states->items[index] = *state;
    } else if (state->value != 0) {
        add(engine, state);
    }
}

static void keep_word(uint32_t node, uint32_t bit, uint32_t value) {
    JuiEngine *engine = context_engine();
    keep(engine, &(JuiItemState){engine->frame.row[node], engine->frame.item[node] ^ bit, value});
}

uint32_t jui_frame_scrolled(const JuiEngine *engine, uint32_t node) {
    return kept(engine, node, scroll_bit).value;
}

void jui_frame_scroll_to(JuiEngine *engine, uint32_t node, uint32_t offset) {
    keep(engine, &(JuiItemState){engine->frame.row[node], engine->frame.item[node] ^ scroll_bit, offset});
}

uint32_t context_local_flags(uint32_t node) {
    const JuiEngine *engine = context_engine();
    return engine->item_states.count == 0 ? 0 : kept(engine, node, local_flag_bit).value;
}

void context_set_local_flag(uint32_t node, uint32_t slot, bool value) {
    uint32_t mask = (uint32_t)1 << slot;
    uint32_t flags = context_local_flags(node);
    keep_word(node, local_flag_bit, value ? flags | mask : flags & ~mask);
}

uint32_t sdk_state(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    bool item = engine->frame.item[node] != jui_row_none;
    return item ? kept(engine, node, 0).value : jui_component_state(&engine->tables, engine->frame.row[node]);
}

void sdk_set_state(SdkNode node, uint32_t value) {
    if (!context_node(node)) {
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
    return context_node(node) ? kept(context_engine(), node, anchor_bit).value : 0;
}

void sdk_set_anchor(SdkNode node, uint32_t value) {
    if (context_node(node)) {
        keep_word(node, anchor_bit, value);
    }
}

static void forget_all(JuiEngine *engine, uint32_t surface, uint32_t row) {
    JuiItemStates *states = &engine->item_states;
    uint32_t i = 0;
    while (i < states->count) {
        uint32_t own = states->items[i].row;
        if (own == row || jui_component_surface(&engine->tables, own) == surface) {
            forget(states, i);
        } else {
            i++;
        }
    }
}

void jui_frame_item_states_forget(JuiEngine *engine, uint32_t surface) {
    forget_all(engine, surface, jui_row_none);
}

void jui_frame_row_states_forget(JuiEngine *engine, uint32_t row) {
    forget_all(engine, jui_row_none, row);
}

void jui_frame_moved_states_forget(JuiEngine *engine, uint32_t component, uint32_t surface) {
    uint32_t row = jui_component_row(&engine->tables, component);
    if (row != jui_row_none && jui_component_surface(&engine->tables, row) != surface) {
        jui_frame_row_states_forget(engine, row);
    }
}
