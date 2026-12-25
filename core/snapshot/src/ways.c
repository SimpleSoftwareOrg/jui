#include "internal.h"

#include <string.h>

uint32_t snapshot_ways_size(const JuiSnapshotState *state) {
    return state->move_count * sizeof(JuiMotionKept) + state->open_count * sizeof(JuiOpenOverlay) + state->await_count * sizeof(JuiAwait);
}

void snapshot_ways(Sink *sink, const JuiEngine *engine, const JuiSnapshotState *state, const JuiMotionKept *moves) {
    jui_replay_put(sink->replay, moves, state->move_count * sizeof *moves);
    jui_replay_put(sink->replay, engine->open, state->open_count * sizeof *engine->open);
    jui_replay_put(sink->replay, engine->awaits.entries, state->await_count * sizeof *engine->awaits.entries);
}

void snapshot_ways_restore(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes) {
    JuiMotionKept moves[jui_motion_kept_cap];
    uint32_t moves_end = state->move_count * sizeof *moves;
    uint32_t open_bytes = state->open_count * sizeof *engine->open;
    memcpy(moves, bytes, moves_end);
    jui_motion_restore(engine, moves, state->move_count);
    memcpy(engine->open, bytes + moves_end, open_bytes);
    engine->open_count = state->open_count;
    engine->open_sequence = state->open_count > 0 ? engine->open[state->open_count - 1].sequence : 0;
    memcpy(engine->awaits.entries, bytes + moves_end + open_bytes, state->await_count * sizeof *engine->awaits.entries);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < state->await_count; i++) {
        if (engine->awaits.entries[i].length <= jui_await_path_bytes) {
            engine->awaits.entries[kept] = engine->awaits.entries[i];
            kept++;
        }
    }
    engine->awaits.count = kept;
}
