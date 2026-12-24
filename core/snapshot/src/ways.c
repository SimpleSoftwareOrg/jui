#include "internal.h"

#include <string.h>

uint32_t snapshot_open_keep(const JuiEngine *engine, JuiOpenOverlay kept[jui_overlay_cap]) {
    for (uint32_t i = 0; i < engine->open_count; i++) {
        kept[i] = engine->open[i];
        kept[i].row = jui_component_slot_id(&engine->tables, kept[i].row);
    }
    return engine->open_count;
}

uint32_t snapshot_ways_size(const JuiSnapshotState *state) {
    return state->move_count * sizeof(JuiMotionKept) + state->open_count * sizeof(JuiOpenOverlay);
}

static void restore_open(JuiEngine *engine, const JuiOpenOverlay *open) {
    engine->open[engine->open_count] = *open;
    engine->open[engine->open_count].row = jui_component_row(&engine->tables, open->row);
    engine->open_count++;
    engine->open_sequence = open->sequence > engine->open_sequence ? open->sequence : engine->open_sequence;
}

void snapshot_ways_restore(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes) {
    SnapshotWays ways;
    uint32_t moves_end = state->move_count * sizeof(JuiMotionKept);
    memcpy(ways.moves, bytes, moves_end);
    memcpy(ways.open, bytes + moves_end, state->open_count * sizeof *ways.open);
    jui_motion_restore(engine, ways.moves, state->move_count);
    engine->open_count = 0;
    for (uint32_t i = 0; i < state->open_count; i++) {
        restore_open(engine, &ways.open[i]);
    }
}
