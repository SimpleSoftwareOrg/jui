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
    uint32_t focus_slot;
    uint32_t focus_item;
    uint32_t focus_list;
    uint32_t focus_index;
    uint32_t caret;
    uint32_t anchor;
    uint32_t cut_slot;
    uint32_t cut_item;
    uint32_t cut_text;
    uint32_t keyboard;
    uint32_t caret_reveal;
    uint32_t hover_slot;
    uint32_t hover_item;
    SdkPoint hover_at;
    uint32_t input_cause;
    uint32_t outbox_sequence;
    uint32_t windows_asked;
    uint32_t rows;
    uint32_t local_bytes;
    uint32_t item_state_count;
    uint32_t item_state_dropped;
    uint32_t said;
    uint32_t say_next;
    uint32_t refused;
    uint32_t told_bytes;
    JuiSnapshotWindow windows[jui_window_cap];
    uint32_t scope_count;
    uint32_t gutter_count;
    JuiGutter gutters[jui_snapshot_gutter_cap];
    JuiDrag drag;
    uint64_t clock;
    uint32_t packages;
    uint32_t tab_pending;
    uint64_t focus_order;
    JuiPress press;
    JuiPress acted;
    JuiMeant meant;
    JuiSnapshotHistory history;
    JuiSnapshotTheme theme;
    uint32_t move_count;
    uint32_t open_count;
    uint32_t kept_lengths;
    uint32_t await_count;
    uint64_t sent_surfaces;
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

bool jui_snapshot_due(const JuiEngine *engine, const JuiReplay *replay);
bool jui_snapshot_write(JuiEngine *engine, JuiReplay *replay);
JuiApplyStatus jui_snapshot_record(JuiEngine *engine, JuiReplay *replay, JuiBytes record);
void jui_snapshot_frame(JuiEngine *engine, JuiReplay *replay);
JuiSnapshotStatus jui_snapshot_find(JuiBytes log, uint32_t *offset, JuiSnapshotState *state);
void jui_snapshot_passed(JuiEngine *engine, const JuiReplayEntry *entry);
JuiSnapshotStatus jui_snapshot_apply(JuiEngine *engine, const JuiReplayEntry *entry);
uint32_t jui_snapshot_bound(const JuiEngine *engine);
bool jui_snapshot_note_packages(const JuiEngine *engine, JuiReplay *replay);

#endif
