#include "internal.h"

#include <string.h>

enum {
    ring_part = jui_replay_ring_bytes / 8,
    ring_nearly_full = jui_replay_ring_bytes - ring_part
};

static void write_inputs(Sink *sink, const JuiEngine *engine) {
    RecordsFrame tick;
    memset(&tick, 0, sizeof tick);
    tick.header.kind = records_kind_frame;
    tick.wall = engine->wall;
    sink_fixed(sink, &engine->viewport_record.header, sizeof engine->viewport_record);
    sink_fixed(sink, &engine->preferences_record.header, sizeof engine->preferences_record);
    sink_fixed(sink, &tick.header, sizeof tick);
}

bool jui_snapshot_write(JuiEngine *engine, JuiReplay *replay) {
    Sink sink = {.replay = replay, .whole = true};
    replay->since_snapshot = 0;
    snapshot_hide(engine, replay);
    write_inputs(&sink, engine);
    for (uint32_t surface = 0; surface < jui_surface_cap && sink.whole; surface++) {
        if (jui_surface_live(&engine->tables, surface)) {
            snapshot_data(&sink, &engine->data, surface);
        }
    }
    if (sink.whole) {
        snapshot_state(&sink, engine);
    }
    replay->snapshot_bytes = replay->since_snapshot;
    replay->lost |= !sink.whole;
    return sink.whole;
}

static bool nearly_dropped(const JuiReplay *replay) {
    return replay->since_snapshot > ring_nearly_full && replay->since_snapshot - replay->snapshot_bytes > ring_part;
}

static bool acted(const JuiEngine *engine, const JuiReplay *replay) {
    return replay->actions_seen != 0 && engine->writer.sequence != replay->actions_seen;
}

bool jui_snapshot_due(const JuiEngine *engine, const JuiReplay *replay) {
    if ((replay->boundaries & jui_replay_boundary_surface) != 0 || acted(engine, replay)) {
        return true;
    }
    return nearly_dropped(replay) && engine->focus.compose_end <= engine->focus.compose_start;
}

static void forget_secret(JuiReplay *replay, uint32_t noted, bool older) {
    if (replay->letters || older) {
        replay->exposed |= replay->letters;
        replay->secret = true;
        jui_replay_restart(replay);
    } else {
        replay->used -= replay->snapshot_bytes;
        replay->header.entries = noted - replay->header.dropped;
        replay->snapshot_bytes = 0;
    }
}

void jui_snapshot_frame(JuiEngine *engine, JuiReplay *replay) {
    uint32_t noted = replay->header.entries + replay->header.dropped;
    bool older = replay->snapshot_bytes > 0;
    if (jui_snapshot_due(engine, replay)) {
        (void)jui_snapshot_write(engine, replay);
    }
    jui_engine_frame(engine);
    snapshot_hide(engine, replay);
    if (replay->hid + (replay->letters ? 1 : 0) > 1) {
        forget_secret(replay, noted, older);
    }
    replay->hid = 0;
    bool sent = acted(engine, replay);
    replay->actions_seen = engine->writer.sequence;
    bool same = jui_replay_note_digest(replay, engine->frame.digest, sent || jui_engine_outbox(engine).length > 0);
    (void)same;
}

static bool other_layout(const JuiReplayEntry *entry) {
    uint64_t layout = 0;
    if (entry->kind != jui_replay_state || entry->bytes.length < sizeof layout) {
        return false;
    }
    memcpy(&layout, entry->bytes.bytes, sizeof layout);
    return layout != jui_snapshot_layout_hash;
}

static JuiSnapshotStatus why_none(JuiBytes log) {
    uint32_t position = 0;
    JuiReplayEntry entry;
    bool foreign = false;
    while (jui_replay_next(log, &position, &entry)) {
        foreign = foreign || other_layout(&entry);
    }
    return foreign ? jui_snapshot_layout : jui_snapshot_malformed;
}

static bool complete(const JuiReplayEntry *entry, uint32_t run, JuiSnapshotState *state) {
    if (entry->kind != jui_replay_state || other_layout(entry) || entry->bytes.length < sizeof *state) {
        return false;
    }
    memcpy(state, entry->bytes.bytes, sizeof *state);
    return state->records == run && run > 0;
}

JuiSnapshotStatus jui_snapshot_find(JuiBytes log, uint32_t *offset, JuiSnapshotState *state) {
    uint32_t position = 0;
    uint32_t run = 0;
    uint32_t run_start = 0;
    bool found = false;
    JuiReplayEntry entry;
    static JuiSnapshotState candidate;
    uint32_t before = position;
    while (jui_replay_next(log, &position, &entry)) {
        run_start = entry.kind == jui_replay_snapshot && run == 0 ? before : run_start;
        if (complete(&entry, run, &candidate)) {
            *offset = run_start;
            *state = candidate;
            found = true;
        }
        run = entry.kind == jui_replay_snapshot ? run + 1 : 0;
        before = position;
    }
    return found ? jui_snapshot_ok : why_none(log);
}

static bool apply_part(JuiEngine *engine, JuiBytes bytes) {
    RecordsHeader header;
    if (bytes.length < sizeof header) {
        return false;
    }
    memcpy(&header, bytes.bytes, sizeof header);
    if (header.kind != snapshot_values_kind) {
        return jui_engine_apply(engine, bytes) == jui_apply_ok;
    }
    JuiBytes values = {bytes.bytes + sizeof header, bytes.length - sizeof header};
    return header.length == bytes.length && snapshot_data_restore(engine, header.sequence, values);
}

void jui_snapshot_passed(JuiEngine *engine, const JuiReplayEntry *entry) {
    if (entry->kind == jui_replay_state) {
        JuiMotionKept kept[jui_motion_kept_cap];
        (void)jui_motion_keep(engine, kept);
    }
}

JuiSnapshotStatus jui_snapshot_apply(JuiEngine *engine, const JuiReplayEntry *entry) {
    if (entry->kind == jui_replay_state) {
        return snapshot_restore(engine, entry->bytes);
    }
    bool applied = entry->kind == jui_replay_snapshot && apply_part(engine, entry->bytes);
    return applied ? jui_snapshot_ok : jui_snapshot_malformed;
}
