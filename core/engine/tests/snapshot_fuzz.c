#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "core/snapshot/snapshot.h"
#include "kit.h"

enum { input_most = 16384 };

static JuiEngine engine;
static JuiEngine twin;
static JuiReplay replay;
static uint8_t log_bytes[sizeof(JuiReplayHeader) + jui_replay_ring_bytes];
static uint8_t first_bytes[jui_replay_ring_bytes];
static _Alignas(8) uint8_t input[sizeof(RecordsHeader) + input_most];
static RecordsHeader head;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static JuiBytes values_of(const JuiEngine *target) {
    jui_replay_init(&replay, 1);
    bool whole = jui_snapshot_write(target, &replay);
    JuiBytes log = {log_bytes, jui_replay_export(&replay, log_bytes, sizeof log_bytes)};
    uint32_t offset = 0;
    JuiReplayEntry entry;
    JuiBytes values = {0, 0};
    while (whole && jui_replay_next(log, &offset, &entry) && entry.kind == jui_replay_snapshot) {
        values = entry.bytes;
    }
    return values;
}

static JuiSnapshotStatus apply(JuiEngine *target, JuiBytes bytes) {
    JuiReplayEntry entry = {jui_replay_snapshot, bytes};
    return jui_snapshot_apply(target, &entry);
}

static void prepare(void) {
    if (head.length == 0) {
        jui_engine_init(&engine);
        kit_create(&engine);
        jui_engine_init(&twin);
        kit_create(&twin);
        memcpy(&head, values_of(&engine).bytes, sizeof head);
    }
    (void)jui_data_open(&engine.data, kit_surface);
    (void)jui_data_open(&twin.data, kit_surface);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    prepare();
    uint32_t length = size < input_most ? (uint32_t)size : input_most;
    head.length = (uint32_t)sizeof head + length;
    memcpy(input, &head, sizeof head);
    memcpy(input + sizeof head, data, length);
    (void)apply(&engine, (JuiBytes){input, head.length});
    JuiBytes written = values_of(&engine);
    if (written.length == 0) {
        return 0;
    }
    memcpy(first_bytes, written.bytes, written.length);
    JuiBytes first = {first_bytes, written.length};
    if (apply(&twin, first) != jui_snapshot_ok) {
        __builtin_trap();
    }
    JuiBytes second = values_of(&twin);
    if (second.length != first.length || memcmp(second.bytes, first.bytes, first.length) != 0) {
        __builtin_trap();
    }
    return 0;
}
