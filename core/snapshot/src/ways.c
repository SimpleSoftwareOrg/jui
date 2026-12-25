#include "internal.h"

#include <string.h>

uint32_t snapshot_ways_size(const JuiSnapshotState *state) {
    uint32_t awaited = state->await_count * sizeof(JuiAwait);
    return state->move_count * sizeof(JuiMotionKept) + state->open_count * sizeof(JuiOpenOverlay) + awaited + sizeof(JuiPressEffect);
}

void snapshot_ways(Sink *sink, const JuiEngine *engine, const JuiSnapshotState *state, const JuiMotionKept *moves) {
    JuiPressEffect effect = engine->effect;
    effect.place.row = jui_component_slot_id(&engine->tables, effect.place.row);
    jui_replay_put(sink->replay, moves, state->move_count * sizeof *moves);
    jui_replay_put(sink->replay, engine->open, state->open_count * sizeof *engine->open);
    jui_replay_put(sink->replay, engine->awaits.entries, state->await_count * sizeof *engine->awaits.entries);
    jui_replay_put(sink->replay, &effect, sizeof effect);
}

static uint32_t awaits_restore(JuiEngine *engine, const uint8_t *bytes, uint32_t count) {
    uint32_t kept = 0;
    for (uint32_t i = 0; i < count; i++) {
        JuiAwait *entry = &engine->awaits.entries[kept];
        memcpy(entry, bytes + i * sizeof *entry, sizeof *entry);
        kept += entry->length <= jui_await_path_bytes ? 1 : 0;
    }
    engine->awaits.count = kept;
    return count * sizeof *engine->awaits.entries;
}

void snapshot_ways_restore(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes) {
    JuiMotionKept moves[jui_motion_kept_cap];
    const uint8_t *place = bytes;
    memcpy(moves, place, state->move_count * sizeof *moves);
    jui_motion_restore(engine, moves, state->move_count);
    place += state->move_count * sizeof *moves;
    memcpy(engine->open, place, state->open_count * sizeof *engine->open);
    engine->open_count = state->open_count;
    engine->open_sequence = state->open_count > 0 ? engine->open[state->open_count - 1].sequence : 0;
    place += state->open_count * sizeof *engine->open;
    place += awaits_restore(engine, place, state->await_count);
    memcpy(&engine->effect, place, sizeof engine->effect);
    engine->effect.place.row = jui_component_row(&engine->tables, engine->effect.place.row);
}
