#ifndef JUI_CORE_SNAPSHOT_SRC_INTERNAL_H
#define JUI_CORE_SNAPSHOT_SRC_INTERNAL_H

#include "core/snapshot/snapshot.h"

typedef struct {
    JuiReplay *replay;
    uint32_t records;
    bool whole;
} Sink;

uint32_t sink_padded(uint32_t length);
bool sink_open(Sink *sink, RecordsHeader *header, uint32_t kind, uint32_t length);
void sink_close(Sink *sink, uint32_t written, uint32_t length);
void sink_fixed(Sink *sink, RecordsHeader *header, uint32_t kind, uint32_t size);
void snapshot_data(Sink *sink, const JuiData *data, uint32_t surface);
void snapshot_state(Sink *sink, const JuiEngine *engine);
JuiSnapshotStatus snapshot_restore(JuiEngine *engine, JuiBytes bytes);
uint32_t snapshot_routing_size(const JuiRouteBook *book);
void snapshot_routing(Sink *sink, const JuiRouteBook *book);
bool snapshot_routing_restore(JuiRouting *routing, JuiBytes bytes);

#endif
