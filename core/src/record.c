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

static void note_font(JuiBytes font) {
    if (replay.header.entries == 0) {
        jui_replay_set_font(&replay, fonts_noted, render_digest(0, font.bytes, font.length));
        fonts_noted++;
    }
}

static JuiApplyStatus apply_on_tape(JuiEngine *engine, JuiBytes record) {
    if (replay.header.entries == 0 && !jui_eval_regex_here()) {
        jui_snapshot_note_packages(engine, &replay);
    }
    return jui_snapshot_record(engine, &replay, record);
}

static void on_tape(const JuiEngine *engine, uint32_t moment, JuiBytes bytes) {
    switch (moment) {
        case core_started:
            jui_replay_init(&replay, records_layout_hash ^ sdk_abi_hash);
            break;
        case core_package_added:
            jui_snapshot_note_packages(engine, &replay);
            break;
        case core_font_added:
            note_font(bytes);
            break;
        default:
            fonts_noted = 0;
            break;
    }
}

static void frame_on_tape(JuiEngine *engine) {
    jui_snapshot_frame(engine, &replay);
}

const CoreListener core_listener = {on_tape, apply_on_tape, frame_on_tape};
