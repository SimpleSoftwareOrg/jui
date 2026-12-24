#include <limits.h>
#include <string.h>

#include "pass.h"

enum {
    settle_budget = 4000000,
    microseconds_per_second = 1000000,
    detail_data = 1,
    detail_action = 2
};

static const uint64_t hash_start = 14695981039346656037ull;
static const uint64_t hash_prime = 1099511628211ull;

static uint64_t mix(uint64_t hash, uint64_t value) {
    uint64_t mixed = hash;
    for (uint32_t shift = 0; shift < sizeof value * CHAR_BIT; shift += CHAR_BIT) {
        mixed = (mixed ^ ((value >> shift) & UINT8_MAX)) * hash_prime;
    }
    return mixed;
}

static uint64_t mix_bytes(uint64_t hash, JuiBytes bytes) {
    uint64_t mixed = hash;
    for (uint32_t i = 0; i < bytes.length; i++) {
        mixed = (mixed ^ bytes.bytes[i]) * hash_prime;
    }
    return mixed;
}

static uint64_t value_hash(const JuiData *data, uint32_t node, uint64_t hash) {
    JuiKind kind = jui_data_kind(data, node);
    uint64_t mixed = mix_bytes(mix(hash, kind), jui_data_key(data, node));
    if (kind == jui_kind_bool) {
        return mix(mixed, jui_data_flag(data, node) ? 1 : 0);
    }
    if (kind == jui_kind_number) {
        JuiNumber number = jui_data_number(data, node);
        return mix(mix(mixed, (uint64_t)number.mantissa), number.scale);
    }
    if (kind == jui_kind_string) {
        return mix_bytes(mixed, jui_data_text(data, node));
    }
    return kind == jui_kind_object || kind == jui_kind_array ? mix(mixed, jui_data_count(data, node)) : mixed;
}

static uint32_t pending[jui_data_node_cap];

uint64_t timeline_data_hash(const JuiData *data) {
    uint64_t hash = hash_start;
    uint32_t count = 0;
    for (uint32_t surface = 0; surface < jui_data_surface_cap; surface++) {
        uint32_t root = data->roots[surface];
        hash = mix(hash, root);
        if (root < jui_data_node_cap && count < jui_data_node_cap) {
            pending[count++] = root;
        }
    }
    for (uint32_t visits = 0; count > 0 && visits < jui_data_node_cap; visits++) {
        uint32_t node = pending[--count];
        hash = value_hash(data, node, hash);
        for (uint32_t child = data->first[node]; child < jui_data_node_cap && count < jui_data_node_cap; child = data->next[child]) {
            pending[count++] = child;
        }
    }
    return hash;
}

static uint32_t newest_action(const JuiEngine *engine, uint32_t seen) {
    JuiBytes outbox = jui_engine_outbox(engine);
    uint32_t newest = seen;
    uint32_t offset = 0;
    while (offset + records_header_bytes <= outbox.length) {
        RecordsHeader header;
        memcpy(&header, outbox.bytes + offset, sizeof header);
        if (header.length < records_header_bytes || header.length > outbox.length - offset) {
            return newest;
        }
        newest = header.kind == records_kind_action && header.sequence > newest ? header.sequence : newest;
        offset += header.length;
    }
    return newest;
}

static bool is_input(uint32_t kind) {
    return kind == records_kind_pointer || kind == records_kind_key || kind == records_kind_text || kind == records_kind_a11y_action;
}

static void note_pointer(InvariantTimeline *timeline, JuiBytes record) {
    RecordsPointer pointer;
    if (record.length < sizeof pointer) {
        return;
    }
    memcpy(&pointer, record.bytes, sizeof pointer);
    timeline->presses += pointer.phase == records_pointer_down || pointer.phase == records_pointer_up ? 1 : 0;
    timeline->moves += pointer.phase == records_pointer_move ? 1 : 0;
    timeline->mouse = pointer.phase != records_pointer_cancel && (pointer.buttons & records_button_touch) == 0;
    if (pointer.phase == records_pointer_down) {
        timeline->gesture = true;
        timeline->gesture_ending = false;
        timeline->addressed = true;
    } else if (timeline->gesture && (pointer.phase == records_pointer_up || pointer.phase == records_pointer_cancel)) {
        timeline->gesture_ending = true;
    }
}

static void note_key(InvariantTimeline *timeline, JuiBytes record) {
    RecordsKey key;
    if (record.length < sizeof key) {
        return;
    }
    memcpy(&key, record.bytes, sizeof key);
    timeline->tabs += key.phase == records_key_down && key.code == records_key_named_base + records_named_tab ? 1 : 0;
}

void timeline_note(InvariantTimeline *timeline, JuiBytes record) {
    RecordsHeader header;
    memcpy(&header, record.bytes, sizeof header);
    timeline->records++;
    if (header.kind < records_kind_pointer || header.kind == records_kind_log_append) {
        timeline->messages++;
        timeline->round_trip_ending = timeline->round_trip;
        timeline->scope_count = header.kind == records_kind_surface_delete ? 0 : timeline->scope_count;
        return;
    }
    uint64_t time = 0;
    if (record.length >= sizeof header + sizeof time) {
        memcpy(&time, record.bytes + sizeof header, sizeof time);
        timeline->now = time > timeline->now ? time : timeline->now;
    }
    if (is_input(header.kind)) {
        timeline->last_input = time > 0 ? time : timeline->now;
        timeline->addressed |= header.kind != records_kind_pointer;
        timeline->touched |= timeline->addressed;
    }
    if (header.kind == records_kind_pointer) {
        note_pointer(timeline, record);
        timeline->touched |= timeline->gesture;
    }
    if (header.kind == records_kind_key) {
        note_key(timeline, record);
    }
}

typedef struct {
    bool editing;
    uint32_t length;
    uint32_t caret;
} EditTrace;

static EditTrace edit_trace(JuiEngine *engine) {
    JuiEditState state;
    memset(&state, 0, sizeof state);
    EditTrace trace = {jui_frame_edit_state(engine, &state), state.text.length, state.selection_end};
    return trace;
}

static bool edit_moved(const InvariantTimeline *timeline, EditTrace trace) {
    return trace.editing && timeline->editing && (trace.length != timeline->edit_length || trace.caret != timeline->edit_caret);
}

static void check_settles(const Pass *pass, uint64_t data, bool animating) {
    const InvariantTimeline *timeline = &pass->checks->timeline;
    bool late = timeline->last_input > 0 && timeline->now > timeline->last_input + settle_budget;
    if (!animating || !late || timeline_wake_only_clock(pass->engine, data)) {
        return;
    }
    pass_found(pass, "settles", jui_row_none, (uint32_t)((timeline->now - timeline->last_input) / microseconds_per_second));
}

static void steady(const Pass *pass, uint64_t data, bool animating) {
    const InvariantTimeline *timeline = &pass->checks->timeline;
    uint64_t digest = pass->frame->digest;
    bool quiet = timeline->records == 0 && !timeline->animating && !animating;
    if (quiet && digest != timeline->digest) {
        pass_found(pass, "no_ghost_frame", pass_focused(pass->engine), 0);
    }
    uint32_t newest = newest_action(pass->engine, timeline->action_sequence);
    bool inputs_only = timeline->records > 0 && timeline->messages == 0;
    bool pressed_action = newest > timeline->action_sequence && timeline->presses > 0;
    uint32_t cause = pressed_action ? detail_action : (data != timeline->data ? detail_data : 0);
    bool dense = (pass->checks->options & invariant_sparse) == 0;
    bool edited = cause == detail_data && edit_moved(timeline, edit_trace(pass->engine));
    if (dense && inputs_only && cause != 0 && !edited && digest == timeline->digest) {
        pass_found(pass, "input_reflected", pass_focused(pass->engine), cause);
    }
    check_settles(pass, data, animating);
}

void rule_timeline(const Pass *pass) {
    InvariantTimeline *timeline = &pass->checks->timeline;
    uint64_t data = timeline_data_hash(&pass->engine->data);
    bool animating = jui_engine_animating(pass->engine);
    uint32_t newest = newest_action(pass->engine, timeline->action_sequence);
    if (timeline->started) {
        steady(pass, data, animating);
    }
    timeline_states(pass);
    timeline_scopes(pass);
    timeline->gesture = timeline->gesture && !timeline->gesture_ending;
    timeline->gesture_ending = false;
    timeline->round_trip = (timeline->round_trip && !timeline->round_trip_ending) || newest > timeline->action_sequence;
    timeline->round_trip_ending = false;
    timeline->addressed = newest > timeline->action_sequence;
    timeline->action_sequence = newest;
    EditTrace trace = edit_trace(pass->engine);
    timeline->editing = trace.editing;
    timeline->edit_length = trace.length;
    timeline->edit_caret = trace.caret;
    timeline->digest = pass->frame->digest;
    timeline->data = data;
    timeline->animating = animating;
    timeline->records = 0;
    timeline->messages = 0;
    timeline->presses = 0;
    timeline->tabs = 0;
    timeline->moves = 0;
    timeline->started = true;
}
