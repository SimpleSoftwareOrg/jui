#ifndef JUI_CORE_REPLAY_REPLAY_H
#define JUI_CORE_REPLAY_REPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"
#include "records/records.h"

enum {
    jui_replay_ring_bytes = 65536,
    jui_replay_font_cap = 8,
    jui_replay_font_first = 7,
    jui_replay_magic = 0x5249554a,
    jui_replay_format = 1,
    jui_replay_entry_bytes = 8
};

typedef enum {
    jui_replay_input = 1,
    jui_replay_message = 2,
    jui_replay_frame = 3,
    jui_replay_snapshot = 4,
    jui_replay_state = 5,
    jui_replay_package = 6
} JuiReplayKind;

typedef enum {
    jui_replay_boundary_surface = 1,
    jui_replay_boundary_action = 2,
    jui_replay_after_secret = 4
} JuiReplayBoundary;

typedef struct {
    uint32_t magic;
    uint32_t format;
    uint64_t build;
    uint64_t atlas;
    uint64_t catalogs[records_cap_catalog];
    uint64_t fonts[jui_replay_font_cap];
    uint32_t entries;
    uint32_t dropped;
} JuiReplayHeader;

typedef struct {
    uint32_t message;
    uint32_t first;
    uint32_t count;
} JuiReplayMessage;

typedef struct {
    uint64_t digest;
    uint32_t boundaries;
    uint32_t reserved;
} JuiReplayFrame;

typedef struct {
    uint32_t bound;
    uint32_t reserved;
} JuiReplayPackages;

typedef struct {
    uint32_t kind;
    JuiBytes bytes;
} JuiReplayEntry;

typedef struct {
    JuiReplayHeader header;
    _Alignas(8) uint8_t ring[jui_replay_ring_bytes];
    uint32_t start;
    uint32_t used;
    JuiReplayMessage pending;
    uint32_t boundaries;
    uint32_t cursor;
    uint32_t actions_seen;
    uint32_t since_snapshot;
    uint32_t snapshot_bytes;
    uint32_t hid;
    bool lost;
    bool secret;
    bool letters;
    bool exposed;
} JuiReplay;

void jui_replay_init(JuiReplay *replay, uint64_t build);
void jui_replay_restart(JuiReplay *replay);
void jui_replay_set_catalog(JuiReplay *replay, uint32_t slot, uint64_t hash);
void jui_replay_set_font(JuiReplay *replay, uint32_t slot, uint64_t hash);
__attribute__((warn_unused_result)) bool jui_replay_note_input(JuiReplay *replay, JuiBytes record);
__attribute__((warn_unused_result)) bool jui_replay_note_message(JuiReplay *replay, const JuiReplayMessage *message);
__attribute__((warn_unused_result)) bool jui_replay_note_frame(JuiReplay *replay, const JuiReplayFrame *frame);
__attribute__((warn_unused_result)) bool jui_replay_note_packages(JuiReplay *replay, uint32_t bound);
__attribute__((warn_unused_result)) bool jui_replay_note_record(JuiReplay *replay, JuiBytes record);
__attribute__((warn_unused_result)) bool jui_replay_note_veiled(JuiReplay *replay, JuiBytes record);
void jui_replay_unveil(JuiReplay *replay, JuiBytes record);
__attribute__((warn_unused_result)) bool jui_replay_note_digest(JuiReplay *replay, uint64_t digest, bool acted);
__attribute__((warn_unused_result)) bool jui_replay_open(JuiReplay *replay, uint32_t kind, uint32_t length);
void jui_replay_put(JuiReplay *replay, const void *bytes, uint32_t length);
void jui_replay_put_veiled(JuiReplay *replay, const void *bytes, uint32_t length);
__attribute__((warn_unused_result)) uint32_t jui_replay_export(const JuiReplay *replay, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t jui_replay_size(const JuiReplay *replay);
__attribute__((warn_unused_result)) uint32_t jui_replay_slice(const JuiReplay *replay, uint32_t offset, uint8_t *out, uint32_t capacity);
__attribute__((warn_unused_result)) bool jui_replay_header(JuiBytes log, JuiReplayHeader *header);
__attribute__((warn_unused_result)) bool jui_replay_fonts_late(const JuiReplayHeader *header);
__attribute__((warn_unused_result)) bool jui_replay_next(JuiBytes log, uint32_t *offset, JuiReplayEntry *entry);

#endif
