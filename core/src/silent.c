#include "core/src/internal.h"

static void ignored(const JuiEngine *engine, uint32_t moment, JuiBytes bytes) {
    (void)engine;
    (void)moment;
    (void)bytes;
}

const CoreListener core_listener = {ignored, jui_engine_apply, jui_engine_frame};
