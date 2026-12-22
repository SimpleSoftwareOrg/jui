#ifndef JUI_CORE_FRAME_FRAME_H
#define JUI_CORE_FRAME_FRAME_H

#include "core/frame/caps.h"
#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"
#include "core/eval/eval.h"
#include "core/expr/expr.h"
#include "core/frame/calls.h"
#include "core/frame/hints.h"
#include "core/frame/drags.h"
#include "core/frame/input.h"
#include "core/frame/marks.h"
#include "core/frame/reads.h"
#include "core/frame/rows.h"
#include "core/frame/states.h"
#include "core/scroll/scroll.h"
#include "core/sdk/sdk.h"
#include "core/tables/tables.h"

enum {
    jui_frame_node_cap = JUI_FRAME_NODE_CAP,
    jui_frame_hidden_bits = 32,
    jui_frame_level_cap = 64,
    jui_draw_cap = JUI_DRAW_CAP,
    jui_frame_text_bytes = JUI_FRAME_TEXT_BYTES,
    jui_target_cap = JUI_TARGET_CAP,
    jui_clip_cap = 64,
    jui_a11y_cap = JUI_A11Y_CAP,
    jui_ink_cap = 64,
    jui_list_window = 48,
    jui_outbox_bytes = 16384,
    jui_edit_bytes = 1024,
    jui_local_bytes = 2048,
    jui_payload_bytes = 8192,
    jui_placeholder_width = 160,
    jui_pointer_unit = 64,
    jui_scale_unit = 1024,
    jui_catalog_name_bytes = 256,
    jui_window_cap = 8,
    jui_action_digest_cap = 64,
    jui_scroll_cap = JUI_SCROLL_CAP,
    jui_scroll_slop = 8,
    jui_scroll_line = 40,
    jui_overlay_cap = 8,
    jui_scope_cap = 8,
    jui_description_cap = 32,
    jui_editor_cap = 32,
    jui_history_cap = 64,
    jui_history_bytes = 8192,
    jui_history_can_undo = 1,
    jui_history_can_redo = 2,
    jui_long_press_us = 500000,
    jui_click_us = 500000,
    jui_click_limit = 3,
    jui_us_per_ms = 1000,
    jui_bits_per_byte = 8,
    jui_point_cap = 1024,
    jui_selection_cap = 8,
    jui_selection_keys = 256,
    jui_shortcut_cap = 32,
    jui_shortcut_primary = 256,
    jui_clip_layer = 1073741824,
    jui_scroll_bar_inset = 2,
    jui_scroll_bar_least = 24,
    jui_scroll_bar_opaque = 255,
    jui_scroll_bar_hold_us = 250000,
    jui_scroll_bar_appear_us = 100000,
    jui_scroll_bar_still_us = 500000,
    jui_scroll_bar_fade_us = 300000
};

typedef enum {
    jui_pointer_down,
    jui_pointer_up,
    jui_pointer_move,
    jui_pointer_leave,
    jui_pointer_scroll
} JuiPointerPhase;

typedef enum {
    jui_apply_ok,
    jui_apply_malformed,
    jui_apply_unknown_kind,
    jui_apply_integrity,
    jui_apply_catalog,
    jui_apply_data,
    jui_apply_full,
    jui_apply_expression
} JuiApplyStatus;

typedef enum {
    jui_draw_rect = 1,
    jui_draw_text = 2,
    jui_draw_icon = 3,
    jui_draw_stroke = 4,
    jui_draw_fill = 5,
    jui_draw_area = 6,
    jui_draw_arc = 7,
    jui_draw_image = 8,
    jui_draw_scrim = 9
} JuiDrawKind;

typedef struct {
    uint32_t kind;
    SdkPoint point;
    SdkSize size;
    uint32_t style;
    uint32_t text_offset;
    uint32_t text_length;
    uint32_t clip;
    uint32_t node;
} JuiDraw;

typedef struct {
    SdkPoint point;
    SdkSize size;
} JuiRect;

typedef struct {
    uint32_t node;
    uint32_t row;
    uint32_t item;
    JuiRect rect;
} JuiTarget;

typedef struct {
    uint32_t node;
    uint32_t role;
    uint32_t flags;
    uint32_t text_offset;
    uint32_t text_length;
    uint32_t value_offset;
    uint32_t value_length;
} JuiA11y;

typedef struct {
    uint32_t node;
    JuiRect rect;
    uint32_t content;
    uint32_t offset;
    uint32_t axis;
    uint32_t remainder;
    int32_t over;
} JuiScroll;

typedef struct {
    int32_t across;
    int32_t down;
} JuiShift;

typedef struct {
    uint32_t node;
    uint32_t caller;
    uint32_t layer;
    uint32_t placed;
    uint32_t children;
    uint32_t from;
    uint32_t boxed;
    uint32_t box_style;
    JuiRect box;
    uint32_t first_target;
} JuiOverlay;

typedef struct {
    uint32_t node;
    uint32_t trap;
} JuiScopeMark;

typedef struct {
    uint32_t node;
    uint32_t offset;
    uint32_t length;
} JuiDescription;

typedef struct {
    uint32_t node;
    uint32_t slot;
    uint32_t flags;
} JuiSelectionMark;

typedef struct {
    uint32_t node;
    uint32_t code;
    uint32_t modifiers;
} JuiShortcut;

typedef struct {
    uint32_t row[jui_frame_node_cap];
    uint32_t context[jui_frame_node_cap];
    uint32_t parent[jui_frame_node_cap];
    uint32_t first[jui_frame_node_cap];
    uint32_t count[jui_frame_node_cap];
    uint32_t item[jui_frame_node_cap];
    uint32_t index[jui_frame_node_cap];
    uint32_t clip[jui_frame_node_cap];
    uint32_t inner[jui_frame_node_cap];
    uint32_t shift[jui_frame_node_cap];
    SdkSize max[jui_frame_node_cap];
    SdkSize size[jui_frame_node_cap];
    SdkPoint point[jui_frame_node_cap];
    uint32_t depth[jui_frame_node_cap];
    uint32_t hidden[jui_frame_node_cap / jui_frame_hidden_bits];
    uint32_t unmounted[jui_frame_node_cap / jui_frame_hidden_bits];
    JuiMarks marks;
    uint32_t current;
    uint32_t nodes;
    JuiDraw draws[jui_draw_cap];
    uint32_t draw_count;
    uint8_t text[jui_frame_text_bytes];
    uint32_t text_used;
    JuiReads reads;
    JuiRect clips[jui_clip_cap];
    uint32_t clip_count;
    JuiTarget targets[jui_target_cap];
    uint32_t target_count;
    JuiA11y a11y[jui_a11y_cap];
    uint32_t a11y_count;
    JuiA11yRows a11y_rows;
    JuiScroll scrolls[jui_scroll_cap];
    uint32_t scroll_count;
    JuiDragAreas drag_areas;
    uint32_t ink_node[jui_ink_cap];
    uint32_t ink_style[jui_ink_cap];
    uint32_t ink_count;
    JuiOverlay overlays[jui_overlay_cap];
    uint32_t overlay_count;
    uint32_t modal_first;
    JuiScopeMark scope_marks[jui_scope_cap];
    uint32_t scope_mark_count;
    JuiDescription descriptions[jui_description_cap];
    uint32_t description_count;
    uint32_t refused;
    uint64_t digest;
    SdkPoint points[jui_point_cap];
    uint32_t point_count;
    uint32_t editor_node;
    uint32_t editor_marks[jui_editor_cap];
    uint32_t editor_mark_flags[jui_editor_cap];
    uint32_t editor_mark_count;
    uint32_t escape_node;
    bool overlay_wanted;
    uint32_t editor_style;
    uint32_t shift_node;
    uint32_t shift_slot;
    uint32_t text_shift;
    SdkPoint editor_point;
    bool editor_changed;
    JuiRect caret_rect;
    uint32_t masked[jui_frame_node_cap / jui_frame_hidden_bits];
    JuiSelectionMark selections[jui_selection_cap];
    uint32_t selection_count;
    JuiShortcut shortcuts[jui_shortcut_cap];
    uint32_t shortcut_count;
    uint32_t text_evals;
} JuiFrame;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t caret;
    uint32_t anchor;
    uint32_t pressed_row;
    uint32_t hover_row;
    uint32_t hover_item;
    bool keyboard;
    uint32_t slot;
    uint32_t compose_start;
    uint32_t compose_end;
    uint32_t clicks;
    uint64_t click_time;
    SdkPoint click_point;
    uint32_t click_row;
    bool selecting;
    bool select_all;
    bool caret_reveal;
    uint32_t tab_pending;
} JuiFocus;

typedef enum {
    jui_pick_caret,
    jui_pick_extend,
    jui_pick_word,
    jui_pick_all
} JuiPick;

typedef struct {
    JuiBytes text;
    uint32_t selection_start;
    uint32_t selection_end;
    uint32_t compose_start;
    uint32_t compose_end;
    JuiRect caret;
    uint32_t flags;
} JuiEditState;

typedef struct {
    uint32_t row;
    uint32_t first;
    uint32_t count;
} JuiWindowReport;

typedef struct {
    uint32_t row;
    uint32_t axis;
    uint32_t start;
    uint32_t start_offset;
    uint32_t last;
    uint32_t velocity;
    uint64_t motion_clock;
    uint32_t fling_duration;
    uint32_t fling_distance;
    uint32_t travelled;
    bool forward;
    bool pressed;
    bool dragging;
    bool gliding;
    uint32_t extent;
    int64_t start_pull;
    int32_t over;
    uint32_t speed;
    uint32_t travel;
    uint32_t carried;
    bool carried_forward;
    bool springing;
    bool held;
    bool hovering;
    uint32_t spring_age;
    int64_t spring_place;
    int64_t spring_speed;
    bool thumb;
    uint32_t grab;
    uint32_t bar_row;
    bool bar_hold;
    uint64_t bar_hold_at;
    bool bar_seen;
    uint32_t moved_row;
    uint64_t moved_at;
    uint64_t shown_at;
} JuiDrag;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t layer;
    uint32_t sequence;
} JuiOpenOverlay;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t opener_row;
    uint32_t opener_item;
    uint32_t trap;
} JuiScope;

typedef struct {
    uint64_t down;
    SdkPoint point;
    uint32_t row;
    uint32_t item;
    bool armed;
} JuiLongPress;

typedef enum {
    jui_change_other,
    jui_change_typing,
    jui_change_erasing,
    jui_change_composing,
    jui_change_pasting
} JuiChangeKind;

typedef struct {
    uint32_t start;
    uint32_t before;
    uint32_t after;
    uint32_t kind;
    uint32_t cause;
} JuiChange;

typedef struct {
    JuiChange changes[jui_history_cap];
    uint32_t count;
    uint32_t done;
    uint32_t used;
    uint32_t surface;
    uint32_t caret;
    uint32_t kind;
    uint32_t hint;
    uint32_t hint_caret;
    _Alignas(8) uint8_t bytes[jui_history_bytes];
} JuiHistory;

typedef struct {
    JuiTables tables;
    JuiData data;
    JuiExpr expr;
    JuiFrame frame;
    JuiFocus focus;
    _Alignas(8) uint8_t outbox[jui_outbox_bytes];
    RecordsWriter writer;
    uint32_t catalog_of[records_cap_catalog];
    uint32_t catalog_hash[records_cap_catalog];
    uint8_t catalog_name[records_cap_catalog][jui_catalog_name_bytes];
    uint32_t catalog_name_length[records_cap_catalog];
    uint32_t catalog_wanted;
    JuiSizeHints size_hints;
    const SdkPackage *packages[records_cap_catalog];
    JuiRouting routing;
    uint32_t surface;
    SdkSize viewport;
    uint32_t scale;
    uint64_t wall;
    uint32_t input_cause;
    bool input_unsettled;
    uint32_t input_modifiers;
    uint8_t edit[jui_edit_bytes];
    _Alignas(8) uint8_t local[jui_local_bytes];
    uint8_t payload[jui_payload_bytes];
    JuiWindowReport windows[jui_window_cap];
    uint32_t window_next;
    uint64_t action_digest[jui_action_digest_cap];
    uint32_t action_count;
    uint32_t protocol_sequence;
    RecordsViewport viewport_record;
    RecordsPreferences preferences_record;
    JuiDrag drag;
    JuiVelocity drag_samples;
    uint64_t clock;
    const SdkPackage *call_package;
    uint32_t call_node;
    uint32_t call_slot;
    JuiOpenOverlay open[jui_overlay_cap];
    uint32_t open_count;
    uint32_t open_sequence;
    bool overlay_evicted;
    JuiScope scopes[jui_scope_cap];
    uint32_t scope_count;
    JuiLongPress long_press;
    uint64_t wake_at;
    uint32_t requests;
    uint8_t clip[jui_edit_bytes];
    uint32_t clip_length;
    JuiHostCalls calls;
    JuiHistory history;
    uint32_t primary_modifier;
    JuiItemStates item_states;
    JuiPressShown press_shown;
    JuiLocalTexts local_texts;
    JuiCapture capture;
} JuiEngine;

void jui_frame_enter(JuiEngine *engine);
JuiEngine *jui_frame_call_open(JuiEngine *engine);
void jui_frame_call_close(JuiEngine *outer);
JuiApplyStatus jui_frame_data_write(JuiEngine *engine, const RecordsDataWrite *record);
JuiApplyStatus jui_frame_data_delete(JuiEngine *engine, const RecordsDataDelete *record);
uint64_t jui_frame_digest(const JuiFrame *frame);
bool jui_frame_send(JuiEngine *engine, uint32_t row, uint32_t length);
bool jui_frame_window_send(JuiEngine *engine, const JuiWindowReport *seen, JuiBytes path, uint32_t length);
JuiBytes jui_engine_outbox(const JuiEngine *engine);
JuiSaveChunk jui_engine_save_take(JuiEngine *engine);
JuiRouteChange jui_engine_route_take(const JuiEngine *engine);
uint64_t jui_engine_action_digest(const JuiEngine *engine, uint32_t index);
bool jui_frame_hidden(const JuiFrame *frame, uint32_t node);
bool jui_frame_disabled(const JuiFrame *frame, uint32_t node);
uint32_t jui_frame_overlay_of(const JuiFrame *frame, uint32_t node);
void jui_frame_scrim(JuiEngine *engine, uint32_t node);
void jui_frame_overlay_panel(JuiEngine *engine, uint32_t overlay);
uint32_t jui_frame_owner(const JuiFrame *frame, uint32_t node);
bool jui_frame_within(const JuiFrame *frame, uint32_t node, uint32_t ancestor);
void jui_frame_hide(JuiFrame *frame, uint32_t node);
void jui_engine_outbox_clear(JuiEngine *engine);
JuiBytes jui_engine_draw_text(const JuiEngine *engine, const JuiDraw *draw);
bool jui_frame_editor_at(const JuiEngine *engine, uint32_t node);
bool jui_frame_editor_key(JuiEngine *engine, uint32_t key);
void jui_frame_editor_text(JuiEngine *engine, const JuiTextInput *input);
bool jui_frame_undo(JuiEngine *engine, uint32_t surface);
bool jui_frame_redo(JuiEngine *engine, uint32_t surface);
void jui_frame_history_forget(JuiEngine *engine, uint32_t surface);
void jui_frame_item_states_forget(JuiEngine *engine, uint32_t surface);
void jui_frame_local_texts_forget(JuiEngine *engine, uint32_t surface);
uint32_t jui_frame_history_state(const JuiEngine *engine, uint32_t surface);
void jui_frame_editor_pick(JuiEngine *engine, SdkPoint point, JuiPick pick);
bool jui_frame_edit_state(JuiEngine *engine, JuiEditState *state);
JuiBytes jui_frame_selection(JuiEngine *engine);
uint32_t jui_frame_selection_of(const JuiFrame *frame, uint32_t node);
uint32_t jui_frame_selection_items(const JuiEngine *engine, uint32_t node);
uint32_t jui_frame_selection_container(const JuiEngine *engine, uint32_t node);
void jui_frame_selection_item(JuiEngine *engine, uint32_t node);
void jui_frame_hint(JuiEngine *engine, uint32_t node);
void jui_frame_accessibility(JuiEngine *engine, uint32_t node, bool keep_name);
void jui_frame_accessibility_details(JuiEngine *engine, uint32_t node);
void jui_frame_selection_announce(JuiEngine *engine, uint32_t node);

#include "core/frame/scroll.h"

#endif
