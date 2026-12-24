#include "internal.h"
#include "core/host/host.h"

#include <stddef.h>
#include <string.h>

static const uint32_t scopes_end = sizeof(JuiSnapshotState) + jui_scope_cap * sizeof(JuiScope);

enum {
    local_head = sizeof(SnapshotLocal),
    jui_snapshot_local_cap = sizeof(uint32_t) + jui_local_text_cap * (local_head + jui_local_text_bytes),
    told_head = offsetof(JuiTold, text)
};

static uint32_t slot_of(const JuiEngine *engine, uint32_t row) {
    return row == jui_row_none ? jui_row_none : jui_component_slot_id(&engine->tables, row);
}

static uint32_t row_of(const JuiEngine *engine, uint32_t slot) {
    return slot == jui_row_none ? jui_row_none : jui_component_row(&engine->tables, slot);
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
        state->windows[i].slot = slot_of(engine, engine->windows[i].row);
        state->windows[i].item = engine->windows[i].item;
        state->windows[i].first = engine->windows[i].first;
        state->windows[i].count = engine->windows[i].count;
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
        state->gutters[i].row = slot_of(engine, frame->gutters[i].row);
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
    state->press.place.row = slot_of(engine, engine->press.place.row);
    state->acted = engine->acted;
    state->acted.place.row = slot_of(engine, engine->acted.place.row);
    state->meant = engine->meant;
    state->meant.place.row = slot_of(engine, engine->meant.place.row);
    state->meant.told.row = slot_of(engine, engine->meant.told.row);
    state->drag = engine->drag;
    state->drag.place.row = slot_of(engine, engine->drag.place.row);
    state->drag.bar.row = slot_of(engine, engine->drag.bar.row);
    state->drag.moved.row = slot_of(engine, engine->drag.moved.row);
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
        SnapshotLocal head = {slot_of(engine, text->row), text->item, text->length};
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

static void put_item_states(Sink *sink, const JuiEngine *engine) {
    const JuiItemStates *states = &engine->item_states;
    uint32_t count = item_state_count(states);
    for (uint32_t i = 0; i < count; i++) {
        const JuiItemState *item = &states->items[i];
        JuiSnapshotItemState saved = {slot_of(engine, item->row), item->item, item->value, states->anchors[i]};
        jui_replay_put(sink->replay, &saved, sizeof saved);
    }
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

static void fill_focus(const JuiEngine *engine, JuiSnapshotState *state) {
    state->focus_slot = slot_of(engine, engine->focus.row);
    state->focus_item = engine->focus.item;
    state->focus_list = engine->focus.list;
    state->focus_index = engine->focus.index;
    state->caret = engine->focus.caret;
    state->anchor = engine->focus.anchor;
    state->cut_slot = slot_of(engine, engine->focus.cut_row);
    state->cut_item = engine->focus.cut_item;
    state->cut_text = engine->focus.cut_text;
    state->keyboard = engine->focus.keyboard;
    state->caret_reveal = engine->focus.caret_reveal;
    state->tab_pending = engine->focus.tab_pending;
    state->focus_order = engine->focus.order;
    state->hover_slot = slot_of(engine, engine->focus.hover_row);
    state->hover_item = engine->focus.hover_item;
    state->hover_at = engine->focus.hover_at;
}

static void fill_theme(JuiSnapshotTheme *target) {
    JuiHostTheme saved = jui_host_theme_state();
    target->theme = saved.theme;
    target->mode = saved.mode;
    target->density = saved.density;
    target->high_contrast = saved.high_contrast;
    target->reduced_motion = saved.reduced_motion;
    target->phone = saved.phone;
    target->text_scale_percent = saved.text_scale_percent;
}

static void fill_notice(const JuiEngine *engine, JuiSnapshotState *state) {
    state->said = engine->surface < jui_surface_cap ? engine->notices[engine->surface].said : jui_said_nothing;
    state->say_next = engine->say_next;
    state->refused = engine->surface < jui_surface_cap && engine->notices[engine->surface].refused ? 1 : 0;
}

static void fill_state(const JuiEngine *engine, JuiSnapshotState *state) {
    memset(state, 0, sizeof *state);
    state->layout_hash = jui_snapshot_layout_hash;
    state->sequence = engine->protocol_sequence;
    state->surface = engine->surface;
    fill_focus(engine, state);
    state->input_cause = engine->input_cause;
    state->outbox_sequence = engine->writer.sequence;
    fill_windows(engine, state);
    fill_gutters(engine, state);
    state->scope_count = engine->scope_count;
    state->item_state_dropped = engine->item_states.dropped;
    fill_notice(engine, state);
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

bool jui_snapshot_note_packages(const JuiEngine *engine, JuiReplay *replay) {
    bool noted = jui_replay_note_packages(replay, jui_snapshot_bound(engine));
    replay->lost = replay->lost || !noted;
    return noted;
}

static void put_rows(Sink *sink, const JuiEngine *engine) {
    for (uint32_t row = 0; row < jui_row_cap; row++) {
        JuiSnapshotRow kept_row = {slot_of(engine, row), jui_component_state(&engine->tables, row)};
        if (kept(engine, row)) {
            jui_replay_put(sink->replay, &kept_row, sizeof kept_row);
        }
    }
}

static void fill_history(const JuiHistory *line, JuiSnapshotHistory *saved) {
    saved->count = line->count;
    saved->done = line->done;
    saved->used = line->used;
    saved->surface = line->surface;
    saved->caret = line->caret;
    saved->kind = line->kind;
    saved->hint = line->hint;
    saved->hint_caret = line->hint_caret;
}

static uint32_t history_size(const JuiSnapshotHistory *saved) {
    return saved->count * change_bytes + saved->used;
}

static void put_history(Sink *sink, const JuiHistory *line) {
    jui_replay_put(sink->replay, line->changes, line->count * change_bytes);
    jui_replay_put(sink->replay, line->bytes, line->used);
}

static void put_kept(Sink *sink, const JuiEngine *engine) {
    put_locals(sink, engine);
    put_item_states(sink, engine);
}

static void put_told(Sink *sink, const JuiEngine *engine, uint32_t length) {
    jui_replay_put(sink->replay, &engine->told, length);
}

static void fill_parts(JuiEngine *engine, JuiSnapshotState *state, JuiMotionKept *moves) {
    state->packages = jui_snapshot_bound(engine);
    state->local_bytes = locals_size(&engine->local_texts);
    state->item_state_count = item_state_count(&engine->item_states);
    fill_history(&engine->history, &state->history);
    state->move_count = jui_motion_keep(engine, moves);
    state->told_bytes = engine->told.count == 0 ? 0 : told_head + engine->told.length;
}

static uint32_t parts_end(const JuiSnapshotState *state) {
    uint32_t items_end = scopes_end + state->local_bytes + state->item_state_count * saved_item_bytes;
    return items_end + state->rows * sizeof(JuiSnapshotRow) + state->move_count * sizeof(JuiMotionKept) + state->told_bytes;
}

void snapshot_state(Sink *sink, JuiEngine *engine) {
    static JuiSnapshotState state;
    JuiMotionKept moves[jui_motion_kept_cap];
    fill_state(engine, &state);
    state.records = sink->records;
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
    jui_replay_put(sink->replay, moves, state.move_count * sizeof *moves);
    put_told(sink, engine, state.told_bytes);
    put_history(sink, &engine->history);
    snapshot_routing(sink, &engine->routing.book);
}

static void restore_drag(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->drag = state->drag;
    engine->drag.place.row = row_of(engine, state->drag.place.row);
    engine->drag.bar.row = row_of(engine, state->drag.bar.row);
    engine->drag.moved.row = row_of(engine, state->drag.moved.row);
}

static void restore_hover(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->focus.hover_row = row_of(engine, state->hover_slot);
    engine->focus.hover_item = state->hover_item;
    engine->focus.hover_at = state->hover_at;
}

static void restore_focused_item(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->focus.row = row_of(engine, state->focus_slot);
    engine->focus.item = state->focus_item;
    engine->focus.list = state->focus_list;
    engine->focus.index = state->focus_index;
    engine->focus.cut_row = row_of(engine, state->cut_slot);
    engine->focus.cut_item = state->cut_item;
    engine->focus.cut_text = state->cut_text;
}

static void restore_notice(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->say_next = state->say_next;
    if (state->surface < jui_surface_cap) {
        JuiNotice *notice = &engine->notices[state->surface];
        notice->said = state->said & UINT8_MAX;
        notice->refused = state->refused != 0;
        notice->told = state->said == jui_said_too_long ? 1u << jui_limit_action : 0;
    }
}

static void restore_focus(JuiEngine *engine, const JuiSnapshotState *state) {
    engine->surface = state->surface;
    restore_focused_item(engine, state);
    engine->focus.caret = state->caret;
    engine->focus.anchor = state->anchor;
    engine->focus.keyboard = state->keyboard & UINT8_MAX;
    engine->focus.caret_reveal = state->caret_reveal & UINT8_MAX;
    engine->focus.tab_pending = state->tab_pending;
    engine->focus.order = state->focus_order;
    engine->input_cause = state->input_cause;
    engine->protocol_sequence = state->sequence;
    records_writer_open(&engine->writer, engine->outbox, jui_outbox_bytes, state->outbox_sequence);
    engine->action_count = 0;
    restore_notice(engine, state);
    restore_hover(engine, state);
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

static void restore_row(JuiEngine *engine, const uint8_t *bytes) {
    JuiSnapshotRow kept_row;
    memcpy(&kept_row, bytes, sizeof kept_row);
    uint32_t row = row_of(engine, kept_row.slot);
    if (row != jui_row_none) {
        jui_component_set_state(&engine->tables, row, kept_row.state);
    }
}

static bool history_fits(const JuiSnapshotHistory *saved) {
    return saved->count <= jui_history_cap && saved->done <= saved->count && saved->used <= jui_history_bytes;
}

static bool sized(const JuiSnapshotState *state, uint32_t length) {
    bool fits = state->local_bytes <= jui_snapshot_local_cap && state->item_state_count <= jui_item_state_cap && state->rows <= jui_row_cap;
    fits = fits && state->gutter_count <= jui_snapshot_gutter_cap && state->move_count <= jui_motion_kept_cap;
    bool told = state->told_bytes == 0 || (state->told_bytes >= told_head && state->told_bytes <= sizeof(JuiTold));
    return fits && told && history_fits(&state->history) && length >= parts_end(state) + history_size(&state->history);
}

static void restore_history(JuiEngine *engine, const JuiSnapshotHistory *saved, const uint8_t *bytes) {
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
    JuiHostTheme theme = {saved->theme, saved->mode, saved->density, saved->high_contrast,
                          saved->reduced_motion, saved->phone, saved->text_scale_percent};
    return jui_host_theme_restore(&theme);
}

static bool restore_told(JuiEngine *engine, const uint8_t *bytes, uint32_t length) {
    engine->told = (JuiTold){0};
    memcpy(&engine->told, bytes, length);
    return length == 0 || engine->told.length == length - told_head;
}

static void restore_moves(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes) {
    JuiMotionKept moves[jui_motion_kept_cap];
    memcpy(moves, bytes, state->move_count * sizeof *moves);
    jui_motion_restore(engine, moves, state->move_count);
}

static JuiSnapshotStatus restore_body(JuiEngine *engine, const JuiSnapshotState *state, JuiBytes bytes) {
    uint32_t locals_end = scopes_end + state->local_bytes;
    uint32_t items_end = locals_end + state->item_state_count * saved_item_bytes;
    uint32_t rows_end = items_end + state->rows * sizeof(JuiSnapshotRow);
    uint32_t moves_end = parts_end(state);
    uint32_t history_end = moves_end + history_size(&state->history);
    restore_heads(engine, state);
    restore_scopes(engine, state, bytes.bytes + sizeof *state);
    (void)restore_locals(engine, (JuiBytes){bytes.bytes + scopes_end, state->local_bytes});
    restore_item_states(engine, state, bytes.bytes + locals_end);
    for (uint32_t i = 0; i < state->rows; i++) {
        restore_row(engine, bytes.bytes + items_end + i * sizeof(JuiSnapshotRow));
    }
    restore_history(engine, &state->history, bytes.bytes + moves_end);
    restore_moves(engine, state, bytes.bytes + rows_end);
    bool themed = restore_theme(&state->theme) && restore_told(engine, bytes.bytes + moves_end - state->told_bytes, state->told_bytes);
    bool restored = snapshot_routing_restore(&engine->routing, (JuiBytes){bytes.bytes + history_end, bytes.length - history_end});
    return restored && themed ? jui_snapshot_ok : jui_snapshot_malformed;
}

JuiSnapshotStatus snapshot_restore(JuiEngine *engine, JuiBytes bytes) {
    static JuiSnapshotState state;
    JuiSnapshotStatus status = snapshot_header(&state, bytes);
    if (status != jui_snapshot_ok) {
        return status;
    }
    return restore_body(engine, &state, bytes);
}
