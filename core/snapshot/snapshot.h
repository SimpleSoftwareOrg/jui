#ifndef JUI_CORE_SNAPSHOT_SNAPSHOT_H
#define JUI_CORE_SNAPSHOT_SNAPSHOT_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"
#include "core/frame/motion.h"
#include "core/replay/replay.h"

enum { jui_snapshot_gutter_cap = 32 };

typedef struct {
    uint32_t slot;
    uint32_t item;
    uint32_t first;
    uint32_t count;
} JuiSnapshotWindow;

typedef struct {
    uint32_t count;
    uint32_t done;
    uint32_t used;
    uint32_t surface;
    uint32_t caret;
    uint32_t kind;
    uint32_t hint;
    uint32_t hint_caret;
    uint64_t typed;
} JuiSnapshotHistory;

typedef struct {
    uint8_t theme;
    uint8_t mode;
    uint8_t density;
    uint8_t high_contrast;
    uint8_t reduced_motion;
    uint8_t phone;
    uint16_t text_scale_percent;
} JuiSnapshotTheme;

typedef enum {
    jui_snapshot_ok,
    jui_snapshot_malformed,
    jui_snapshot_layout
} JuiSnapshotStatus;

extern const uint64_t jui_snapshot_layout_hash;

typedef struct {
    uint64_t layout_hash;
    uint32_t records;
    uint32_t sequence;
    uint32_t surface;
    JuiFocus focus;
    uint32_t input_cause;
    uint32_t answered;
    uint32_t outbox_sequence;
    uint32_t windows_asked;
    uint32_t rows;
    uint32_t local_bytes;
    uint32_t item_state_count;
    uint32_t item_state_dropped;
    uint32_t said;
    uint32_t say_next;
    uint32_t notice_flags;
    uint32_t told_bytes;
    JuiSnapshotWindow windows[jui_window_cap];
    uint32_t scope_count;
    uint32_t gutter_count;
    JuiGutter gutters[jui_snapshot_gutter_cap];
    JuiDrag drag;
    uint64_t clock;
    uint32_t packages;
    JuiPress press;
    JuiPress acted;
    JuiMeant meant;
    JuiSnapshotHistory history;
    JuiSnapshotTheme theme;
    uint32_t move_count;
    uint32_t open_count;
    uint32_t kept_lengths;
    uint32_t await_count;
} JuiSnapshotState;

typedef struct {
    uint32_t slot;
    uint32_t state;
} JuiSnapshotRow;

typedef struct {
    uint32_t slot;
    uint32_t item;
    uint32_t value;
    JuiAnchor anchor;
} JuiSnapshotItemState;

__attribute__((warn_unused_result)) bool jui_snapshot_due(const JuiEngine *engine, const JuiReplay *replay);
__attribute__((warn_unused_result)) bool jui_snapshot_write(JuiEngine *engine, JuiReplay *replay);
__attribute__((warn_unused_result)) JuiApplyStatus jui_snapshot_record(JuiEngine *engine, JuiReplay *replay, JuiBytes record);
void jui_snapshot_frame(JuiEngine *engine, JuiReplay *replay);
__attribute__((warn_unused_result)) JuiSnapshotStatus jui_snapshot_find(JuiBytes log, uint32_t *offset, JuiSnapshotState *state);
void jui_snapshot_passed(JuiEngine *engine, const JuiReplayEntry *entry);
__attribute__((warn_unused_result)) JuiSnapshotStatus jui_snapshot_apply(JuiEngine *engine, const JuiReplayEntry *entry);
__attribute__((warn_unused_result)) uint32_t jui_snapshot_bound(const JuiEngine *engine);
void jui_snapshot_note_packages(const JuiEngine *engine, JuiReplay *replay);

#endif
