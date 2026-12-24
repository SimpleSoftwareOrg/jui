#include "core/src/internal.h"

static bool ignored(const JuiEngine *engine, uint32_t moment, JuiBytes bytes) {
    (void)engine;
    (void)moment;
    (void)bytes;
    return true;
}

const CoreListener core_listener = {ignored, jui_engine_apply, jui_engine_frame};
