#include "core/snapshot/snapshot.h"

static bool types_secret(JuiEngine *engine) {
    JuiEditState state;
    return jui_frame_edit_state(engine, &state) && (state.flags & sdk_editor_masked) != 0;
}

JuiApplyStatus jui_snapshot_record(JuiEngine *engine, JuiReplay *replay, JuiBytes record) {
    bool veiled = jui_replay_note_veiled(replay, record);
    if (!veiled) {
        bool noted = jui_replay_note_record(replay, record);
        (void)noted;
    }
    bool refused = engine->text_refused;
    JuiApplyStatus status = jui_engine_apply(engine, record);
    bool secret = veiled && types_secret(engine);
    replay->secret = replay->secret || secret;
    if (veiled && !secret && !refused) {
        jui_replay_unveil(replay, record);
    }
    return status;
}
