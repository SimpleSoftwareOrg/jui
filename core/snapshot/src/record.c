#include "core/frame/editing.h"
#include "internal.h"

void snapshot_hide(JuiEngine *engine, JuiReplay *replay) {
    for (uint32_t node = 0; node < engine->frame.nodes; node++) {
        uint32_t masked = engine->frame.masked[node];
        replay->hid |= masked != 0 ? jui_data_hide(&engine->data, jui_frame_value_node(engine, node, masked - 1)) : 0;
    }
}

static bool types_secret(JuiEngine *engine, JuiReplay *replay) {
    uint32_t node = engine->frame.editor_node;
    if (!jui_frame_editor_at(engine, node)) {
        return false;
    }
    uint32_t value = jui_frame_value_node(engine, node, engine->focus.slot);
    bool masked = engine->frame.masked[node] != 0;
    if (masked) {
        (void)jui_data_hide(&engine->data, value);
    }
    bool marked = jui_data_secret(&engine->data, value);
    replay->exposed |= marked && !masked;
    return marked || masked;
}

JuiApplyStatus jui_snapshot_record(JuiEngine *engine, JuiReplay *replay, JuiBytes record) {
    bool veiled = jui_replay_note_veiled(replay, record);
    if (veiled) {
        snapshot_hide(engine, replay);
    } else {
        bool noted = jui_replay_note_record(replay, record);
        (void)noted;
    }
    bool refused = engine->text_refused;
    JuiApplyStatus status = jui_engine_apply(engine, record);
    bool secret = veiled && types_secret(engine, replay);
    replay->secret |= secret;
    if (veiled && !secret && !refused) {
        jui_replay_unveil(replay, record);
    }
    return status;
}
