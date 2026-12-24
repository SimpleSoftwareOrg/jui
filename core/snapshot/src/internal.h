#ifndef JUI_CORE_SNAPSHOT_SRC_INTERNAL_H
#define JUI_CORE_SNAPSHOT_SRC_INTERNAL_H

#include "core/snapshot/snapshot.h"

typedef struct {
    JuiReplay *replay;
    uint32_t records;
    bool whole;
} Sink;

typedef struct {
    uint32_t slot;
    uint32_t item;
    uint32_t length;
} SnapshotLocal;

typedef struct {
    uint64_t key;
    uint32_t index;
    uint32_t surface;
    uint32_t scope;
    uint32_t state;
    uint32_t serial;
    uint32_t age;
    uint32_t activated;
    uint32_t program_length;
    uint32_t value_length;
    uint32_t reserved;
} SnapshotRoute;

typedef struct {
    uint32_t entries;
    uint32_t error_used;
    uint32_t serial_next;
    uint32_t scope_next;
    uint32_t clock_now;
} SnapshotRoutes;

typedef struct {
    JuiMotionKept moves[jui_motion_kept_cap];
    JuiOpenOverlay open[jui_overlay_cap];
} SnapshotWays;

uint32_t sink_padded(uint32_t length);
bool sink_open(Sink *sink, RecordsHeader *header, uint32_t kind, uint32_t length);
void sink_close(Sink *sink, uint32_t written, uint32_t length);
void sink_fixed(Sink *sink, RecordsHeader *header, uint32_t kind, uint32_t size);
void snapshot_data(Sink *sink, const JuiData *data, uint32_t surface);
void snapshot_state(Sink *sink, JuiEngine *engine);
JuiSnapshotStatus snapshot_restore(JuiEngine *engine, JuiBytes bytes);
uint32_t snapshot_open_keep(const JuiEngine *engine, JuiOpenOverlay kept[jui_overlay_cap]);
uint32_t snapshot_ways_size(const JuiSnapshotState *state);
void snapshot_ways_restore(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes);
uint32_t snapshot_routing_size(const JuiRouteBook *book);
void snapshot_routing(Sink *sink, const JuiRouteBook *book);
bool snapshot_routing_restore(JuiRouting *routing, JuiBytes bytes);

#endif
