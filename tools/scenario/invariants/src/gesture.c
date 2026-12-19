#include "pass.h"

enum {
    state_selected = 1,
    state_pressed = 2,
    state_checked = 4,
    state_expanded = 8,
    probe_step = 7,
    row_spread = 31
};

static InvariantInstance *instance_of(InvariantTimeline *timeline, uint32_t row, uint32_t item) {
    uint32_t start = (row * row_spread + item) % invariant_instance_cap;
    for (uint32_t probe = 0; probe < invariant_instance_cap; probe++) {
        InvariantInstance *instance = &timeline->instances[(start + probe * probe_step) % invariant_instance_cap];
        if (!instance->used) {
            if (timeline->instance_count + 1 >= invariant_instance_cap) {
                return 0;
            }
            timeline->instance_count++;
            instance->used = true;
            instance->row = row;
            instance->item = item;
            return instance;
        }
        if (instance->row == row && instance->item == item) {
            return instance;
        }
    }
    return 0;
}

static void note_state(const Pass *pass, uint32_t node, uint32_t bits) {
    const JuiFrame *frame = pass->frame;
    if (!pass_node(frame, node) || frame->row[node] == jui_row_none) {
        return;
    }
    InvariantInstance *instance = instance_of(&pass->checks->timeline, frame->row[node], frame->item[node]);
    if (instance == 0) {
        return;
    }
    if (instance->stamp != pass->checks->frames) {
        instance->stamp = pass->checks->frames;
        instance->now = 0;
        instance->node = node;
    }
    instance->now |= bits;
}

static uint32_t a11y_bits(uint32_t flags) {
    uint32_t bits = (flags & sdk_a11y_selected) != 0 ? state_selected : 0;
    bits |= (flags & sdk_a11y_checked) != 0 ? state_checked : 0;
    return bits | ((flags & sdk_a11y_expanded) != 0 ? state_expanded : 0);
}

static void collect(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        note_state(pass, frame->a11y[i].node, a11y_bits(frame->a11y[i].flags));
    }
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        const JuiDraw *draw = &frame->draws[i];
        note_state(pass, draw->node, (pass_variant(draw) & sdk_variant_pressed) != 0 ? state_pressed : 0);
    }
}

static void forget_counts(InvariantTimeline *timeline) {
    for (uint32_t i = 0; i < invariant_instance_cap; i++) {
        for (uint32_t state = 0; state < invariant_state_count; state++) {
            timeline->instances[i].rises[state] = 0;
            timeline->instances[i].falls[state] = 0;
        }
    }
}

static void count_changes(const Pass *pass, InvariantInstance *instance, bool watched) {
    const InvariantTimeline *timeline = &pass->checks->timeline;
    bool hovering = timeline->moves > 0 && timeline->presses == 0;
    for (uint32_t state = 0; state < invariant_state_count && watched && instance->known; state++) {
        uint32_t bit = 1u << state;
        if (bit == state_pressed && hovering) {
            continue;
        }
        bool was = (instance->before & bit) != 0;
        bool now = (instance->now & bit) != 0;
        instance->rises[state] += !was && now && instance->rises[state] < UINT8_MAX ? 1 : 0;
        instance->falls[state] += was && !now && instance->falls[state] < UINT8_MAX ? 1 : 0;
        if (instance->rises[state] > 1 || instance->falls[state] > 1) {
            pass_found(pass, invariant_gesture_monotone, instance->node, state + 1);
        }
    }
    instance->before = instance->now;
    instance->known = true;
}

void timeline_states(const Pass *pass) {
    InvariantTimeline *timeline = &pass->checks->timeline;
    if (timeline->addressed) {
        forget_counts(timeline);
    }
    collect(pass);
    bool watched = timeline->gesture || timeline->round_trip;
    for (uint32_t i = 0; i < invariant_instance_cap; i++) {
        InvariantInstance *instance = &timeline->instances[i];
        if (instance->used && instance->stamp == pass->checks->frames) {
            count_changes(pass, instance, watched);
        }
    }
}

static uint32_t node_at(const JuiFrame *frame, uint32_t row, uint32_t item) {
    for (uint32_t node = 0; node < frame->nodes && node < jui_frame_node_cap; node++) {
        if (frame->row[node] == row && frame->item[node] == item) {
            return node;
        }
    }
    return jui_row_none;
}

static bool scope_open(const JuiEngine *engine, const InvariantScope *scope) {
    for (uint32_t i = 0; i < engine->scope_count; i++) {
        if (engine->scopes[i].row == scope->row && engine->scopes[i].item == scope->item) {
            return true;
        }
    }
    return false;
}

static void check_return(const Pass *pass, const InvariantScope *scope) {
    const JuiEngine *engine = pass->engine;
    uint32_t opener = scope->opener_row != jui_row_none ? node_at(pass->frame, scope->opener_row, scope->opener_item) : jui_row_none;
    bool returned = engine->focus.row == scope->opener_row && engine->focus.item == scope->opener_item;
    uint32_t focused = pass_focused(engine);
    bool tabbed_out = pass->checks->timeline.tabs > 0 && focused != jui_row_none && pass_target(pass->frame, focused);
    if (opener != jui_row_none && pass_target(pass->frame, opener) && !returned && !tabbed_out) {
        pass_found(pass, invariant_focus_return, opener, 0);
    }
}

void timeline_scopes(const Pass *pass) {
    InvariantTimeline *timeline = &pass->checks->timeline;
    for (uint32_t i = 0; i < timeline->scope_count && timeline->presses == 0; i++) {
        if (timeline->scopes[i].focus_inside && !scope_open(pass->engine, &timeline->scopes[i])) {
            check_return(pass, &timeline->scopes[i]);
        }
    }
    uint32_t focused = pass_focused(pass->engine);
    timeline->scope_count = 0;
    for (uint32_t i = 0; i < pass->engine->scope_count && i < invariant_scope_cap; i++) {
        const JuiScope *scope = &pass->engine->scopes[i];
        uint32_t node = node_at(pass->frame, scope->row, scope->item);
        bool inside = focused != jui_row_none && node != jui_row_none && (focused == node || pass_encloses(pass->frame, node, focused));
        InvariantScope kept = {scope->row, scope->item, scope->opener_row, scope->opener_item, inside};
        timeline->scopes[timeline->scope_count++] = kept;
    }
}
