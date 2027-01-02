#ifndef JUI_CORE_SNAPSHOT_SRC_INTERNAL_H
#define JUI_CORE_SNAPSHOT_SRC_INTERNAL_H

#include <stddef.h>

#include "core/snapshot/snapshot.h"

enum {
    snapshot_values_kind = 0xFFFF,
    snapshot_value_kind = 7,
    snapshot_value_indexed = 8,
    snapshot_value_true = 16,
    snapshot_number_bits = 7,
    snapshot_number_mask = 0x7F,
    snapshot_number_more = 0x80
};

typedef struct {
    JuiReplay *replay;
    uint32_t records;
    uint32_t counted;
    bool counting;
    bool whole;
} Sink;

typedef struct {
    uint32_t slot;
    uint32_t item;
    uint32_t length;
} SnapshotLocal;

typedef struct {
    uint32_t index;
    uint8_t entry[offsetof(JuiRouteEntry, program)];
} SnapshotRoute;

typedef struct {
    uint32_t entries;
    uint32_t error_used;
    uint32_t serial_next;
    uint32_t scope_next;
    uint32_t clock_now;
} SnapshotRoutes;

void snapshot_hide(JuiEngine *engine, JuiReplay *replay);
void snapshot_slot(const JuiEngine *engine, uint32_t *row);
__attribute__((warn_unused_result)) bool sink_open(Sink *sink, RecordsHeader *header, uint32_t kind, uint32_t length);
void sink_fixed(Sink *sink, const RecordsHeader *record, uint32_t size);
void snapshot_data(Sink *sink, const JuiData *data, uint32_t surface);
__attribute__((warn_unused_result)) bool snapshot_data_restore(JuiEngine *engine, uint32_t surface, JuiBytes bytes);
__attribute__((warn_unused_result)) uint32_t snapshot_typed_size(const JuiSnapshotHistory *saved);
__attribute__((warn_unused_result)) bool snapshot_typed_restore(JuiTyped *typed, const uint8_t *bytes, uint32_t size);
void snapshot_state(Sink *sink, JuiEngine *engine);
__attribute__((warn_unused_result)) JuiSnapshotStatus snapshot_restore(JuiEngine *engine, JuiBytes bytes);
__attribute__((warn_unused_result)) uint32_t snapshot_ways_size(const JuiSnapshotState *state);
void snapshot_ways(Sink *sink, const JuiEngine *engine, const JuiSnapshotState *state, const JuiMotionKept *moves);
void snapshot_ways_restore(JuiEngine *engine, const JuiSnapshotState *state, const uint8_t *bytes);
__attribute__((warn_unused_result)) uint32_t snapshot_kept_size(uint32_t lengths);
__attribute__((warn_unused_result)) bool snapshot_kept_fits(uint32_t lengths);
__attribute__((warn_unused_result)) uint32_t snapshot_kept(Sink *sink, const JuiEngine *engine);
void snapshot_kept_restore(JuiEngine *engine, uint32_t lengths, const uint8_t *bytes);
void snapshot_rows_restore(JuiEngine *engine, uint32_t rows, const uint8_t *bytes);
__attribute__((warn_unused_result)) uint32_t snapshot_routing_size(const JuiRouteBook *book);
void snapshot_routing(Sink *sink, const JuiRouteBook *book);
__attribute__((warn_unused_result)) bool snapshot_routing_restore(JuiRouting *routing, JuiBytes bytes);
void snapshot_notice(const JuiEngine *engine, JuiSnapshotState *state);
__attribute__((warn_unused_result)) uint32_t snapshot_told_size(const JuiEngine *engine);
void snapshot_told(Sink *sink, const JuiEngine *engine, uint32_t length);
__attribute__((warn_unused_result)) bool snapshot_told_fits(uint32_t length);
__attribute__((warn_unused_result)) bool snapshot_told_restore(JuiEngine *engine, const uint8_t *bytes, uint32_t length);

#endif
