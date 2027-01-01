#include "internal.h"
#include "core/host/host.h"
#include "rt/conv.h"

#include <stddef.h>
#include <string.h>

static const uint32_t scopes_end = sizeof(JuiSnapshotState) + jui_scope_cap * sizeof(JuiScope);

enum {
    local_head = sizeof(SnapshotLocal),
    jui_snapshot_local_cap = sizeof(uint32_t) + jui_local_text_cap * (local_head + jui_local_text_bytes)
};

static uint32_t slot_of(const JuiEngine *engine, uint32_t row) {
    return jui_component_slot_id(&engine->tables, row);
}

static uint32_t row_of(const JuiEngine *engine, uint32_t slot) {
    return jui_component_row(&engine->tables, slot);
}

static bool kept(const JuiEngine *engine, uint32_t row) {
    bool live = jui_surface_live(&engine->tables, jui_component_surface(&engine->tables, row));
    return live && jui_component_state(&engine->tables, row) != 0;
}

static uint32_t kept_rows(const JuiEngine *engine) {
    uint32_t count = 0;
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        count += kept(engine, row) ? 1 : 0;
    }
    return count;
}

static void fill_windows(const JuiEngine *engine, JuiSnapshotState *state) {
    state->windows_asked = engine->windows_asked;
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        const JuiWindowReport *window = &engine->windows[i];
        state->windows[i] = (JuiSnapshotWindow){window->row, window->item, window->first, window->count};
        snapshot_slot(engine, &state->windows[i].slot);
    }
}

_Static_assert((uint32_t)jui_snapshot_gutter_cap <= (uint32_t)jui_scroll_cap, "a frame holds every note of a snapshot");

static uint32_t gutters_kept(uint32_t count) {
    return count < jui_snapshot_gutter_cap ? count : jui_snapshot_gutter_cap;
}

static void fill_gutters(const JuiEngine *engine, JuiSnapshotState *state) {
    const JuiFrame *frame = &engine->frame;
    state->gutter_count = gutters_kept(frame->gutter_count);
    for (uint32_t i = 0; i < state->gutter_count; i++) {
        state->gutters[i] = frame->gutters[i];
        snapshot_slot(engine, &state->gutters[i].row);
    }
}

static void restore_gutters(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->frame.gutter_count = state->gutter_count;
    for (uint32_t i = 0; i < engine->frame.gutter_count; i++) {
        engine->frame.gutters[i] = state->gutters[i];
        engine->frame.gutters[i].row = row_of(engine, state->gutters[i].row);
    }
}

static void fill_pointer(const JuiEngine *engine, JuiSnapshotState *state) {
    state->press = engine->press;
    snapshot_slot(engine, &state->press.place.row);
    state->acted = engine->acted;
    snapshot_slot(engine, &state->acted.place.row);
    state->meant = engine->meant;
    snapshot_slot(engine, &state->meant.place.row);
    snapshot_slot(engine, &state->meant.told.row);
    state->drag = engine->drag;
    snapshot_slot(engine, &state->drag.place.row);
    snapshot_slot(engine, &state->drag.bar.row);
    snapshot_slot(engine, &state->drag.bar_was.row);
    snapshot_slot(engine, &state->drag.moved.row);
}

static JuiScope scope_slots(const JuiEngine *engine, uint32_t index) {
    JuiScope scope = {0};
    if (index < engine->scope_count) {
        scope = engine->scopes[index];
        snapshot_slot(engine, &scope.row);
        snapshot_slot(engine, &scope.opener_row);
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

enum {
    saved_item_bytes = sizeof(JuiSnapshotItemState),
    change_bytes = sizeof(JuiChange)
};

static uint32_t item_state_count(const JuiItemStates *states) {
    return states->count < jui_item_state_cap ? states->count : jui_item_state_cap;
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
        SnapshotLocal head = {text->row, text->item, text->length};
        snapshot_slot(engine, &head.slot);
        jui_replay_put(sink->replay, &head, sizeof head);
        jui_replay_put(sink->replay, text->bytes, text->length);
    }
}

static uint32_t restore_local(JuiEngine *engine, JuiLocalText *text, JuiBytes rest) {
    SnapshotLocal head = {0, 0, 0};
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

_Static_assert(sizeof(JuiSnapshotItemState) == sizeof(JuiItemState) + sizeof(JuiAnchor), "an item state is written in two parts");
_Static_assert(offsetof(JuiSnapshotItemState, slot) == offsetof(JuiItemState, row), "item state row starts the saved item");
_Static_assert(offsetof(JuiSnapshotItemState, item) == offsetof(JuiItemState, item), "item state item stays second");
_Static_assert(offsetof(JuiSnapshotItemState, value) == offsetof(JuiItemState, value), "item state value stays third");
_Static_assert(offsetof(JuiSnapshotItemState, anchor) == sizeof(JuiItemState), "anchor follows item state");

static void put_item_states(Sink *sink, const JuiEngine *engine) {
    const JuiItemStates *states = &engine->item_states;
    uint32_t count = item_state_count(states);
    for (uint32_t i = 0; i < count; i++) {
        JuiItemState item = states->items[i];
        snapshot_slot(engine, &item.row);
        jui_replay_put(sink->replay, &item, sizeof item);
        jui_replay_put(sink->replay, &states->anchors[i], sizeof states->anchors[i]);
    }
    (void)snapshot_kept(sink, engine);
}

static void restore_item_states(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes) {
    JuiItemStates *states = &engine->item_states;
    states->count = state->item_state_count;
    states->dropped = state->item_state_dropped;
    for (uint32_t i = 0; i < states->count; i++) {
        JuiSnapshotItemState saved;
        memcpy(&saved, bytes + i * sizeof saved, sizeof saved);
        states->items[i].row = row_of(engine, saved.slot);
        states->items[i].item = saved.item;
        states->items[i].value = saved.value;
        states->anchors[i] = saved.anchor;
    }
}

static void fill_focus(const JuiEngine *engine, JuiFocus *focus) {
    *focus = engine->focus;
    snapshot_slot(engine, &focus->row);
    snapshot_slot(engine, &focus->within_row);
    snapshot_slot(engine, &focus->cut_row);
    snapshot_slot(engine, &focus->hover_row);
    snapshot_slot(engine, &focus->click_row);
}

_Static_assert(sizeof(JuiSnapshotTheme) == sizeof(JuiHostTheme), "a snapshot holds the theme as the host has it");
_Static_assert(offsetof(JuiSnapshotTheme, theme) == offsetof(JuiHostTheme, theme), "theme stays in the same place");
_Static_assert(offsetof(JuiSnapshotTheme, mode) == offsetof(JuiHostTheme, mode), "mode stays in the same place");
_Static_assert(offsetof(JuiSnapshotTheme, density) == offsetof(JuiHostTheme, density), "density stays in the same place");
_Static_assert(offsetof(JuiSnapshotTheme, high_contrast) == offsetof(JuiHostTheme, high_contrast), "high_contrast stays in the same place");
_Static_assert(offsetof(JuiSnapshotTheme, reduced_motion) == offsetof(JuiHostTheme, reduced_motion), "reduced_motion stays in the same place");
_Static_assert(offsetof(JuiSnapshotTheme, phone) == offsetof(JuiHostTheme, phone), "phone stays in the same place");
_Static_assert(offsetof(JuiSnapshotTheme, text_scale_percent) == offsetof(JuiHostTheme, text_scale_percent), "in the same places");

static void fill_theme(JuiSnapshotTheme *target) {
    JuiHostTheme saved = jui_host_theme_state();
    memcpy(target, &saved, sizeof saved);
}

static void fill_state(const JuiEngine *engine, JuiSnapshotState *state) {
    memset(state, 0, sizeof *state);
    state->layout_hash = jui_snapshot_layout_hash;
    state->sequence = engine->protocol_sequence;
    state->surface = engine->surface;
    fill_focus(engine, &state->focus);
    state->input_cause = engine->input_cause;
    state->answered = engine->answered;
    state->outbox_sequence = engine->writer.sequence;
    fill_windows(engine, state);
    fill_gutters(engine, state);
    state->scope_count = engine->scope_count;
    state->item_state_dropped = engine->item_states.dropped;
    snapshot_notice(engine, state);
    state->rows = kept_rows(engine);
    fill_pointer(engine, state);
    state->clock = engine->clock;
    fill_theme(&state->theme);
}

uint32_t jui_snapshot_bound(const JuiEngine *engine) {
    uint32_t bound = 0;
    for (uint32_t slot = 0; slot < records_cap_catalog; slot++) {
        bound |= engine->packages[slot] != 0 ? 1u << slot : 0;
    }
    return jui_eval_regex_here() ? bound : bound | jui_eval_no_regex;
}

void jui_snapshot_note_packages(const JuiEngine *engine, JuiReplay *replay) {
    replay->lost |= !jui_replay_note_packages(replay, jui_snapshot_bound(engine));
}

static void put_rows(Sink *sink, const JuiEngine *engine) {
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        if (kept(engine, row)) {
            JuiSnapshotRow kept_row = {slot_of(engine, row), jui_component_state(&engine->tables, row)};
            jui_replay_put(sink->replay, &kept_row, sizeof kept_row);
        }
    }
}

static void fill_history(const JuiEngine *engine, JuiSnapshotHistory *saved) {
    const JuiHistory *line = &engine->history;
    saved->typed = engine->typed.opened;
    saved->count = line->count;
    saved->done = line->done;
    saved->used = line->used;
    saved->surface = line->surface;
    saved->caret = line->caret;
    saved->kind = line->kind;
    saved->hint = line->hint;
    saved->hint_caret = line->hint_caret;
}

static void fill_logged(const JuiEngine *engine, const Sink *sink, JuiSnapshotState *state) {
    state->records = sink->records;
    if (sink->replay->secret) {
        state->focus.cut_text = 0;
        state->focus.compose_over = 0;
    }
    if (!sink->replay->exposed) {
        fill_history(engine, &state->history);
    }
}

static uint32_t history_size(const JuiSnapshotHistory *saved) {
    return saved->count * change_bytes + saved->used + snapshot_typed_size(saved);
}

static void put_history(Sink *sink, const JuiEngine *engine, const JuiSnapshotHistory *saved) {
    const JuiHistory *line = &engine->history;
    jui_replay_put(sink->replay, line->changes, saved->count * change_bytes);
    jui_replay_put(sink->replay, line->bytes, saved->used);
    jui_replay_put(sink->replay, &engine->typed, snapshot_typed_size(saved));
}

static void put_kept(Sink *sink, const JuiEngine *engine) {
    put_locals(sink, engine);
    put_item_states(sink, engine);
}

static void fill_parts(JuiEngine *engine, JuiSnapshotState *state, JuiMotionKept moves[jui_motion_kept_cap]) {
    state->packages = jui_snapshot_bound(engine);
    state->local_bytes = locals_size(&engine->local_texts);
    state->item_state_count = item_state_count(&engine->item_states);
    state->move_count = jui_motion_keep(engine, moves);
    state->open_count = engine->open_count;
    state->kept_lengths = snapshot_kept(0, engine);
    state->told_bytes = snapshot_told_size(engine);
    state->await_count = engine->awaits.count;
}

static uint32_t items_end_of(const JuiSnapshotState *state) {
    return scopes_end + state->local_bytes + state->item_state_count * saved_item_bytes;
}

static uint32_t parts_end(const JuiSnapshotState *state) {
    uint32_t kept_end = items_end_of(state) + snapshot_kept_size(state->kept_lengths);
    return kept_end + state->rows * sizeof(JuiSnapshotRow) + snapshot_ways_size(state) + state->told_bytes;
}

void snapshot_state(Sink *sink, JuiEngine *engine) {
    static JuiSnapshotState state;
    static JuiMotionKept moves[jui_motion_kept_cap];
    fill_state(engine, &state);
    fill_logged(engine, sink, &state);
    fill_parts(engine, &state, moves);
    uint32_t length = parts_end(&state) + history_size(&state.history) + snapshot_routing_size(&engine->routing.book);
    if (!jui_replay_open(sink->replay, jui_replay_state, length)) {
        sink->whole = false;
        return;
    }
    jui_replay_put(sink->replay, &state, sizeof state);
    put_scopes(sink, engine);
    put_kept(sink, engine);
    put_rows(sink, engine);
    snapshot_ways(sink, engine, &state, moves);
    snapshot_told(sink, engine, state.told_bytes);
    put_history(sink, engine, &state.history);
    snapshot_routing(sink, &engine->routing.book);
}

static void restore_drag(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->drag = state->drag;
    engine->drag.place.row = row_of(engine, state->drag.place.row);
    engine->drag.bar.row = row_of(engine, state->drag.bar.row);
    engine->drag.bar_was.row = row_of(engine, state->drag.bar_was.row);
    engine->drag.moved.row = row_of(engine, state->drag.moved.row);
}

static void restore_notice(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->say_next = state->say_next;
    for (uint32_t surface = 0; surface < jui_surface_cap; surface++) {
        engine->notices[surface].sent = state->notice_flags >> surface & 1u;
        engine->notices[surface].refused = state->notice_flags >> (surface + jui_surface_cap) & 1u;
    }
    if (state->surface < jui_surface_cap) {
        JuiNotice *notice = &engine->notices[state->surface];
        notice->said = conv_low_u8(state->said);
        notice->told = state->said == jui_said_too_long || state->said == jui_said_waiting ? 1u << jui_limit_action : 0;
    }
}

static void restore_focus(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->surface = state->surface;
    engine->focus = state->focus;
    engine->focus.row = row_of(engine, state->focus.row);
    engine->focus.within_row = row_of(engine, state->focus.within_row);
    engine->focus.cut_row = row_of(engine, state->focus.cut_row);
    engine->focus.hover_row = row_of(engine, state->focus.hover_row);
    engine->focus.click_row = row_of(engine, state->focus.click_row);
    engine->input_cause = state->input_cause;
    engine->answered = state->answered;
    engine->protocol_sequence = state->sequence;
    records_writer_open(&engine->writer, engine->outbox, jui_outbox_bytes, state->outbox_sequence);
    engine->action_count = 0;
    restore_notice(engine, state);
    restore_drag(engine, state);
    engine->clock = state->clock;
}

static void restore_windows(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->windows_asked = state->windows_asked;
    for (uint32_t i = 0; i < jui_window_cap; i++) {
        engine->windows[i].row = row_of(engine, state->windows[i].slot);
        engine->windows[i].item = state->windows[i].item;
        engine->windows[i].first = state->windows[i].first;
        engine->windows[i].count = state->windows[i].count;
    }
}

static bool history_fits(const JuiSnapshotHistory *saved) {
    return saved->count <= jui_history_cap && saved->done <= saved->count && saved->used <= jui_history_bytes;
}

static bool ways_fit(const JuiSnapshotState *state) {
    return state->move_count <= jui_motion_kept_cap && state->open_count <= jui_overlay_cap && state->await_count <= jui_await_cap;
}

static bool sized(const JuiSnapshotState *state, uint32_t length) {
    bool fits = state->local_bytes <= jui_snapshot_local_cap && state->item_state_count <= jui_item_state_cap && state->rows <= jui_row_cap;
    fits = fits && state->gutter_count <= jui_snapshot_gutter_cap && snapshot_kept_fits(state->kept_lengths) && snapshot_told_fits(state->told_bytes);
    return fits && ways_fit(state) && history_fits(&state->history) && length >= parts_end(state) + history_size(&state->history);
}

static bool restore_history(JuiEngine *engine, const JuiSnapshotHistory *saved, const uint8_t *bytes) {
    JuiHistory *line = &engine->history;
    uint32_t changes = saved->count * change_bytes;
    memcpy(line->changes, bytes, changes);
    memcpy(line->bytes, bytes + changes, saved->used);
    line->count = saved->count;
    line->done = saved->done;
    line->used = saved->used;
    line->surface = saved->surface;
    line->caret = saved->caret;
    line->kind = saved->kind;
    line->hint = saved->hint;
    line->hint_caret = saved->hint_caret;
    return snapshot_typed_restore(&engine->typed, bytes + changes + saved->used, snapshot_typed_size(saved));
}

static void restore_pointer(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->press = state->press;
    engine->press.place.row = row_of(engine, state->press.place.row);
    engine->acted = state->acted;
    engine->acted.place.row = row_of(engine, state->acted.place.row);
    engine->meant = state->meant;
    engine->meant.place.row = row_of(engine, state->meant.place.row);
    engine->meant.told.row = row_of(engine, state->meant.told.row);
}

static void restore_heads(JuiEngine *engine, const JuiSnapshotState *state) {
    restore_focus(engine, state);
    restore_windows(engine, state);
    restore_gutters(engine, state);
    restore_pointer(engine, state);
}

static JuiSnapshotStatus snapshot_header(JuiSnapshotState *state, JuiBytes bytes) {
    uint64_t layout = 0;
    if (bytes.length < sizeof layout) {
        return jui_snapshot_malformed;
    }
    memcpy(&layout, bytes.bytes, sizeof layout);
    if (layout != jui_snapshot_layout_hash) {
        return jui_snapshot_layout;
    }
    if (bytes.length < sizeof *state) {
        return jui_snapshot_malformed;
    }
    memcpy(state, bytes.bytes, sizeof *state);
    return sized(state, bytes.length) ? jui_snapshot_ok : jui_snapshot_malformed;
}

static bool restore_theme(const JuiSnapshotTheme *saved) {
    JuiHostTheme theme;
    memcpy(&theme, saved, sizeof theme);
    return jui_host_theme_restore(&theme);
}

static JuiSnapshotStatus restore_body(JuiEngine *engine, const JuiSnapshotState *state, JuiBytes bytes) {
    uint32_t locals_end = scopes_end + state->local_bytes;
    uint32_t kept_end = items_end_of(state) + snapshot_kept_size(state->kept_lengths);
    uint32_t rows_end = kept_end + state->rows * sizeof(JuiSnapshotRow);
    uint32_t moves_end = parts_end(state);
    uint32_t history_end = moves_end + history_size(&state->history);
    restore_heads(engine, state);
    restore_scopes(engine, state, bytes.bytes + sizeof *state);
    bool typed = restore_locals(engine, (JuiBytes){bytes.bytes + scopes_end, state->local_bytes});
    restore_item_states(engine, state, bytes.bytes + locals_end);
    snapshot_kept_restore(engine, state->kept_lengths, bytes.bytes + items_end_of(state));
    snapshot_rows_restore(engine, state->rows, bytes.bytes + kept_end);
    snapshot_ways_restore(engine, state, bytes.bytes + rows_end);
    bool themed = restore_history(engine, &state->history, bytes.bytes + moves_end) && restore_theme(&state->theme) &&
                  snapshot_told_restore(engine, bytes.bytes + moves_end - state->told_bytes, state->told_bytes);
    bool restored = snapshot_routing_restore(&engine->routing, (JuiBytes){bytes.bytes + history_end, bytes.length - history_end});
    return restored && themed && typed ? jui_snapshot_ok : jui_snapshot_malformed;
}

JuiSnapshotStatus snapshot_restore(JuiEngine *engine, JuiBytes bytes) {
    static JuiSnapshotState state;
    JuiSnapshotStatus status = snapshot_header(&state, bytes);
    if (status != jui_snapshot_ok) {
        return status;
    }
    return restore_body(engine, &state, bytes);
}
