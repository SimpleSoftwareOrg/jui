#include "core/core.h"
#include "core/snapshot/snapshot.h"
#include "core/src/internal.h"

static JuiReplay replay;
static uint32_t fonts_noted;

const JuiReplay *jui_core_replay(void) {
    return &replay;
}

uint32_t jui_web_replay_size(void) {
    return jui_replay_size(&replay);
}

uint32_t jui_web_replay_export(uint32_t offset) {
    return jui_replay_slice(&replay, offset, jui_core_inbox(), jui_core_inbox_bytes);
}

static bool note_font(JuiBytes font) {
    if (replay.header.entries == 0) {
        jui_replay_set_font(&replay, fonts_noted, render_digest(0, font.bytes, font.length));
        fonts_noted++;
    }
    return true;
}

static JuiApplyStatus apply_on_tape(JuiEngine *engine, JuiBytes record) {
    if (replay.header.entries == 0 && !jui_eval_regex_here()) {
        (void)jui_snapshot_note_packages(engine, &replay);
    }
    return jui_snapshot_record(engine, &replay, record);
}

static bool on_tape(const JuiEngine *engine, uint32_t moment, JuiBytes bytes) {
    switch (moment) {
        case core_started:
            jui_replay_init(&replay, records_layout_hash ^ sdk_abi_hash);
            return true;
        case core_package_added:
            return jui_snapshot_note_packages(engine, &replay);
        case core_font_added:
            return note_font(bytes);
        default:
            fonts_noted = 0;
            return true;
    }
}

static void frame_on_tape(JuiEngine *engine) {
    jui_snapshot_frame(engine, &replay);
}

const CoreListener core_listener = {on_tape, apply_on_tape, frame_on_tape};
