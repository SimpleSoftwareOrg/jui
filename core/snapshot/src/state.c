#include "internal.h"

#include <string.h>

static const uint32_t scopes_end = sizeof(JuiSnapshotState) + jui_scope_cap * sizeof(JuiScope);

typedef struct {
    uint32_t slot;
    uint32_t item;
    uint32_t length;
} LocalHead;

enum {
    local_head = sizeof(LocalHead),
    jui_snapshot_local_cap = sizeof(uint32_t) + jui_local_text_cap * (local_head + jui_local_text_bytes)
};

static uint32_t slot_of(const JuiEngine *engine, uint32_t row) {
    return row == jui_row_none ? jui_row_none : jui_component_slot_id(&engine->tables, row);
}

static uint32_t row_of(const JuiEngine *engine, uint32_t slot) {
    return slot == jui_row_none ? jui_row_none : jui_component_row(&engine->tables, slot);
}

static bool kept(const JuiEngine *engine, uint32_t row) {
    bool live = jui_surface_live(&engine->tables, jui_component_surface(&engine->tables, row));
    return live && (jui_component_state(&engine->tables, row) != 0 || jui_component_extent(&engine->tables, row) != 0);
}

static uint32_t kept_rows(const JuiEngine *engine) {
    uint32_t count = 0;
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        count += kept(engine, row) ? 1 : 0;
    }
    return count;
}

static void fill_windows(const JuiEngine *engine, JuiSnapshotState *state) {
    state->window_next = engine->window_next;
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        state->windows[i].slot = slot_of(engine, engine->windows[i].row);
        state->windows[i].first = engine->windows[i].first;
        state->windows[i].count = engine->windows[i].count;
    }
}

static void fill_pointer(const JuiEngine *engine, JuiSnapshotState *state) {
    state->press_shown = engine->press_shown;
    state->press_shown.row = slot_of(engine, engine->press_shown.row);
    state->capture = engine->capture;
    state->capture.row = slot_of(engine, engine->capture.row);
    state->drag = engine->drag;
    state->drag.row = slot_of(engine, engine->drag.row);
    state->drag.bar_row = slot_of(engine, engine->drag.bar_row);
    state->drag.moved_row = slot_of(engine, engine->drag.moved_row);
    state->press = engine->focus.press;
    state->press.row = slot_of(engine, engine->focus.press.row);
}

static JuiScope scope_slots(const JuiEngine *engine, uint32_t index) {
    JuiScope scope = {0};
    if (index < engine->scope_count) {
        scope = engine->scopes[index];
        scope.row = slot_of(engine, scope.row);
        scope.opener_row = slot_of(engine, scope.opener_row);
    }
    return scope;
}

static void put_scopes(Sink *sink, const JuiEngine *engine) {
    for (uint32_t i = 0; i < jui_scope_cap; i++) {
        JuiScope scope = scope_slots(engine, i);
        jui_replay_put(sink->replay, &scope, sizeof scope);
    }
}

static void restore_scopes(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes) {
    engine->scope_count = state->scope_count < jui_scope_cap ? state->scope_count : jui_scope_cap;
    for (uint32_t i = 0; i < engine->scope_count; i++) {
        JuiScope scope;
        memcpy(&scope, bytes + i * sizeof scope, sizeof scope);
        scope.row = row_of(engine, scope.row);
        scope.opener_row = row_of(engine, scope.opener_row);
        engine->scopes[i] = scope;
    }
}

static uint32_t locals_size(const JuiLocalTexts *texts) {
    uint32_t size = sizeof texts->count;
    for (uint32_t i = 0; i < texts->count && i < jui_local_text_cap; i++) {
        size += local_head + texts->texts[i].length;
    }
    return size;
}

static void put_locals(Sink *sink, const JuiEngine *engine) {
    const JuiLocalTexts *texts = &engine->local_texts;
    jui_replay_put(sink->replay, &texts->count, sizeof texts->count);
    for (uint32_t i = 0; i < texts->count && i < jui_local_text_cap; i++) {
        const JuiLocalText *text = &texts->texts[i];
        LocalHead head = {slot_of(engine, text->row), text->item, text->length};
        jui_replay_put(sink->replay, &head, sizeof head);
        jui_replay_put(sink->replay, text->bytes, text->length);
    }
}

static uint32_t restore_local(JuiEngine *engine, JuiLocalText *text, JuiBytes rest) {
    LocalHead head = {0, 0, 0};
    if (rest.length < sizeof head) {
        return 0;
    }
    memcpy(&head, rest.bytes, sizeof head);
    if (head.length > jui_local_text_bytes || rest.length - sizeof head < head.length) {
        return 0;
    }
    text->row = row_of(engine, head.slot);
    text->item = head.item;
    text->length = head.length;
    memcpy(text->bytes, rest.bytes + sizeof head, head.length);
    return local_head + head.length;
}

static bool restore_locals(JuiEngine *engine, JuiBytes bytes) {
    JuiLocalTexts *texts = &engine->local_texts;
    uint32_t count = 0;
    memcpy(&count, bytes.bytes, bytes.length < sizeof count ? 0 : sizeof count);
    uint32_t used = bytes.length < sizeof count || count > jui_local_text_cap ? bytes.length + 1 : sizeof count;
    for (uint32_t i = 0; i < count && used <= bytes.length; i++) {
        uint32_t step = restore_local(engine, &texts->texts[i], (JuiBytes){bytes.bytes + used, bytes.length - used});
        used = step == 0 ? bytes.length + 1 : used + step;
    }
    texts->count = used == bytes.length ? count : 0;
    return used == bytes.length;
}

static void fill_focus(const JuiEngine *engine, JuiSnapshotState *state) {
    state->focus_slot = slot_of(engine, engine->focus.row);
    state->focus_item = engine->focus.item;
    state->caret = engine->focus.caret;
    state->anchor = engine->focus.anchor;
    state->pressed_slot = slot_of(engine, engine->focus.pressed_row);
    state->keyboard = engine->focus.keyboard ? 1 : 0;
    state->caret_reveal = engine->focus.caret_reveal ? 1 : 0;
    state->hover_slot = slot_of(engine, engine->focus.hover_row);
    state->hover_item = engine->focus.hover_item;
}

static void fill_state(const JuiEngine *engine, JuiSnapshotState *state) {
    memset(state, 0, sizeof *state);
    state->sequence = engine->protocol_sequence;
    state->surface = engine->surface;
    fill_focus(engine, state);
    state->input_cause = engine->input_cause;
    state->outbox_sequence = engine->writer.sequence;
    fill_windows(engine, state);
    state->scope_count = engine->scope_count;
    state->rows = kept_rows(engine);
    fill_pointer(engine, state);
    state->clock = engine->clock;
}

uint32_t jui_snapshot_bound(const JuiEngine *engine) {
    uint32_t bound = 0;
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        bound |= engine->packages[slot] != 0 ? 1u << slot : 0;
    }
    return bound;
}

bool jui_snapshot_note_packages(const JuiEngine *engine, JuiReplay *replay) {
    bool noted = jui_replay_note_packages(replay, jui_snapshot_bound(engine));
    replay->lost = replay->lost || !noted;
    return noted;
}

void snapshot_state(Sink *sink, const JuiEngine *engine) {
    static JuiSnapshotState state;
    fill_state(engine, &state);
    state.records = sink->records;
    state.packages = jui_snapshot_bound(engine);
    state.local_bytes = locals_size(&engine->local_texts);
    if (!jui_replay_open(sink->replay, jui_replay_state, scopes_end + state.local_bytes + state.rows * sizeof(JuiSnapshotRow))) {
        sink->whole = false;
        return;
    }
    jui_replay_put(sink->replay, &state, sizeof state);
    put_scopes(sink, engine);
    put_locals(sink, engine);
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        JuiSnapshotRow kept_row = {slot_of(engine, row), jui_component_state(&engine->tables, row), jui_component_extent(&engine->tables, row)};
        if (kept(engine, row)) {
            jui_replay_put(sink->replay, &kept_row, sizeof kept_row);
        }
    }
}

static void restore_motion(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->drag = state->drag;
    engine->drag.row = row_of(engine, state->drag.row);
    engine->drag.bar_row = row_of(engine, state->drag.bar_row);
    engine->drag.moved_row = row_of(engine, state->drag.moved_row);
    engine->focus.press = state->press;
    engine->focus.press.row = row_of(engine, state->press.row);
}

static void restore_focus(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->surface = state->surface;
    engine->focus.row = row_of(engine, state->focus_slot);
    engine->focus.item = state->focus_item;
    engine->focus.caret = state->caret;
    engine->focus.anchor = state->anchor;
    engine->focus.pressed_row = row_of(engine, state->pressed_slot);
    engine->focus.keyboard = state->keyboard != 0;
    engine->focus.caret_reveal = state->caret_reveal != 0;
    engine->focus.hover_row = row_of(engine, state->hover_slot);
    engine->focus.hover_item = state->hover_item;
    engine->input_cause = state->input_cause;
    engine->protocol_sequence = state->sequence;
    records_writer_open(&engine->writer, engine->outbox, jui_outbox_bytes, state->outbox_sequence);
    engine->action_count = 0;
    restore_motion(engine, state);
    engine->clock = state->clock;
}

static void restore_windows(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->window_next = state->window_next % jui_window_cap;
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        engine->windows[i].row = row_of(engine, state->windows[i].slot);
        engine->windows[i].first = state->windows[i].first;
        engine->windows[i].count = state->windows[i].count;
    }
}

static void restore_row(JuiEngine *engine, const uint8_t *bytes) {
    JuiSnapshotRow kept_row;
    memcpy(&kept_row, bytes, sizeof kept_row);
    uint32_t row = row_of(engine, kept_row.slot);
    if (row != jui_row_none) {
        jui_component_set_state(&engine->tables, row, kept_row.state);
        jui_component_set_extent(&engine->tables, row, kept_row.extent);
    }
}

static bool sized(const JuiSnapshotState *state, uint32_t length) {
    uint32_t locals_end = scopes_end + state->local_bytes;
    bool fits = state->local_bytes <= jui_snapshot_local_cap && state->rows <= jui_row_cap;
    return fits && length == locals_end + state->rows * sizeof(JuiSnapshotRow);
}

static void restore_pointer(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->press_shown = state->press_shown;
    engine->press_shown.row = row_of(engine, state->press_shown.row);
    engine->capture = state->capture;
    engine->capture.row = row_of(engine, state->capture.row);
}

bool snapshot_restore(JuiEngine *engine, JuiBytes bytes) {
    static JuiSnapshotState state;
    memcpy(&state, bytes.bytes, bytes.length < sizeof state ? 0 : sizeof state);
    if (bytes.length < sizeof state || !sized(&state, bytes.length)) {
        return false;
    }
    uint32_t locals_end = scopes_end + state.local_bytes;
    restore_focus(engine, &state);
    restore_windows(engine, &state);
    restore_pointer(engine, &state);
    restore_scopes(engine, &state, bytes.bytes + sizeof state);
    (void)restore_locals(engine, (JuiBytes){bytes.bytes + scopes_end, state.local_bytes});
    for (uint32_t i = 0; i < state.rows; i++) {
        restore_row(engine, bytes.bytes + locals_end + i * sizeof(JuiSnapshotRow));
    }
    return true;
}
