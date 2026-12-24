#ifndef JUI_PLATFORM_NATIVE_DRIVER_SRC_INTERNAL_H
#define JUI_PLATFORM_NATIVE_DRIVER_SRC_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "core/a11y/a11y.h"
#include "core/draw/draw.h"
#include "core/engine/engine.h"
#include "core/replay/replay.h"
#include "platform/native/driver/driver.h"
#include "records/records.h"

enum driver_constants {
    driver_error_bytes = 2048,
    driver_key_bytes = 128,
    driver_key_limit = 64,
    driver_pace_us = 8000
};

struct driver_state {
    JuiEngine engine;
    JuiDrawing drawing;
    JuiA11yMirror mirror;
    struct text_atlas atlas;
    struct render_list list;
    RecordsWriter errors;
    DriverReport report;
    const PackagesList *packages;
    uint32_t outbox_sent;
    uint32_t frames;
    uint32_t tiles;
    bool more;
    bool painted;
    bool errors_out;
    bool editing;
    bool tapped;
    bool replaying;
    bool shown_known;
    RecordsPointer pointer;
    uint64_t shown_digest;
    uint64_t read_digest;
    _Alignas(records_align) uint8_t error_bytes[driver_error_bytes];
    _Alignas(records_align) uint8_t key_bytes[driver_key_bytes];
    struct render_instance storage[driver_part_capacity];
};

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

void driver_apply(struct driver_state *driver, const uint8_t *bytes, uint32_t length);

#endif
