#include "core/host/fonts.h"
#include "core/log/log.h"
#include "core/sdk/sdk.h"
#include "core/snapshot/snapshot.h"
#include "platform/native/driver/driver.h"
#include "platform/native/driver/src/internal.h"
#include "records/records.h"

enum driver_log_defaults {
    driver_log_default_cap = 1,
    driver_log_default_text_bytes = 8192,
    driver_log_default_line_cap = 256,
    driver_log_default_line_bytes = 256,
    driver_log_cap_shift = 56,
    driver_log_text_shift = 32,
    driver_log_line_shift = 16
};

static JuiReplay replay;

static uint64_t log_profile(void) {
    uint64_t caps = (uint64_t)(jui_log_cap ^ driver_log_default_cap);
    uint64_t text = (uint64_t)(jui_log_text_bytes ^ driver_log_default_text_bytes);
    uint64_t lines = (uint64_t)(jui_log_line_cap ^ driver_log_default_line_cap);
    uint64_t line = (uint64_t)(jui_log_line_bytes ^ driver_log_default_line_bytes);
    return (caps << driver_log_cap_shift) ^ (text << driver_log_text_shift) ^ (lines << driver_log_line_shift) ^ line;
}

static void start(void) {
    jui_replay_init(&replay, records_layout_hash ^ sdk_abi_hash ^ log_profile());
}

static JuiApplyStatus apply(JuiEngine *engine, JuiBytes record) {
    return jui_snapshot_record(engine, &replay, record);
}

static void note_packages(const JuiEngine *engine) {
    (void)jui_snapshot_note_packages(engine, &replay);
}

static void note_font(uint32_t file, JuiBytes font) {
    bool system = file == jui_font_noto_fallback || file == jui_font_roboto_fallback;
    uint32_t slot = system ? (uint32_t)driver_font_system_slot : file % driver_font_system_slot;
    if (!system) {
        jui_replay_restart(&replay);
    }
    jui_replay_set_font(&replay, slot, render_digest(replay.header.fonts[slot], font.bytes, font.length));
}

static void frame(JuiEngine *engine) {
    jui_snapshot_frame(engine, &replay);
}

static void passed(JuiEngine *engine, const JuiReplayEntry *entry) {
    jui_snapshot_passed(engine, entry);
}

static bool restore(JuiEngine *engine, const JuiReplayEntry *entry) {
    return jui_snapshot_apply(engine, entry) == jui_snapshot_ok;
}

const DriverRecorder driver_recorder = {&replay, start, apply, note_packages, note_font, frame, passed, restore};
