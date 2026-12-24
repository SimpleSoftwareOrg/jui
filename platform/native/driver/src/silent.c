#include "platform/native/driver/src/internal.h"

static void start(void) {
}

static void skip_packages(const JuiEngine *engine) {
    (void)engine;
}

static void skip_font(uint32_t file, JuiBytes font) {
    (void)file;
    (void)font;
}

static void passed(JuiEngine *engine, const JuiReplayEntry *entry) {
    (void)engine;
    (void)entry;
}

static bool restore(JuiEngine *engine, const JuiReplayEntry *entry) {
    (void)engine;
    (void)entry;
    return false;
}

const DriverRecorder driver_recorder = {0, start, jui_engine_apply, skip_packages, skip_font, jui_engine_frame, passed, restore};
