#ifndef JUI_PLATFORM_NATIVE_DRIVER_SRC_INTERNAL_H
#define JUI_PLATFORM_NATIVE_DRIVER_SRC_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"
#include "core/replay/replay.h"

typedef struct {
    const JuiReplay *replay;
    void (*start)(void);
    JuiApplyStatus (*apply)(JuiEngine *engine, JuiBytes record);
    void (*packages)(const JuiEngine *engine);
    void (*font)(uint32_t file, JuiBytes font);
    void (*frame)(JuiEngine *engine);
    void (*passed)(JuiEngine *engine, const JuiReplayEntry *entry);
    bool (*restore)(JuiEngine *engine, const JuiReplayEntry *entry);
} DriverRecorder;

extern const DriverRecorder driver_recorder;

#endif
