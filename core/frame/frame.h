#ifndef JUI_CORE_FRAME_FRAME_H
#define JUI_CORE_FRAME_FRAME_H

#include "core/frame/caps.h"
#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"
#include "core/eval/eval.h"
#include "core/expr/expr.h"
#include "core/frame/await.h"
#include "core/frame/calls.h"
#include "core/frame/hints.h"
#include "core/frame/history.h"
#include "core/frame/drags.h"
#include "core/frame/ways.h"
#include "core/frame/input.h"
#include "core/frame/loss.h"
#include "core/frame/marks.h"
#include "core/frame/meant.h"
#include "core/frame/press.h"
#include "core/frame/reads.h"
#include "core/frame/rect.h"
#include "core/frame/rows.h"
#include "core/frame/scopes.h"
#include "core/frame/scrolls.h"
#include "core/frame/shown.h"
#include "core/frame/states.h"
#include "core/frame/typed.h"
#include "core/log/log.h"
#include "core/scroll/scroll.h"
#include "core/sdk/sdk.h"
#include "core/tables/tables.h"

enum {
    jui_frame_node_cap = JUI_FRAME_NODE_CAP,
    jui_frame_hidden_bits = 32,
    jui_row_lead = 63,
    jui_row_answers = 64,
    jui_row_line = 128,
    jui_frame_level_cap = 64,
    jui_dialog_bit = 134217728,
    jui_draw_cap = JUI_DRAW_CAP,
    jui_draw_tight = JUI_DRAW_CAP / 4 * 3,
    jui_frame_text_bytes = JUI_FRAME_TEXT_BYTES,
    jui_text_in_place = JUI_FRAME_TEXT_BYTES + 1,
    jui_notice_text_bytes = 36,
    jui_target_cap = JUI_TARGET_CAP,
    jui_clip_cap = 64,
    jui_a11y_cap = JUI_A11Y_CAP,
    jui_ink_cap = 64,
    jui_list_window = 48,
    jui_outbox_bytes = 16384,
    jui_edit_bytes = 4096,
    jui_local_bytes = 4736,
    jui_payload_bytes = 8224,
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
    jui_description_cap = 128,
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
    jui_round_again = 1,
    jui_round_inside = 2,
    jui_round_narrow = 4,
    jui_round_edge = 8,
    jui_weight_floor = 3,
    jui_scroll_bar_inset = 2,
    jui_scroll_bar_least = 24,
    jui_scroll_bar_opaque = 255,
    jui_hover_rest_us = 100000,
    jui_scroll_bar_hold_us = 100000,
    jui_scroll_bar_appear_us = 100000,
    jui_scroll_bar_still_us = 1500000,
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
    jui_draw_scrim = 9,
    jui_draw_way = 10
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
    uint32_t row;
    uint32_t item;
    SdkSize box;
    uint32_t height;
} JuiGutter;

typedef struct {
    uint32_t node;
    uint32_t caller;
    uint32_t layer;
    uint32_t placed;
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
    JuiBytes text;
    uint32_t node;
    uint32_t slot;
    uint32_t marks;
    bool kept;
} JuiHeading;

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
    uint32_t left_out[jui_frame_node_cap / jui_frame_hidden_bits];
    uint32_t kept[jui_frame_node_cap / jui_frame_hidden_bits];
    uint8_t rows[jui_frame_node_cap];
    uint8_t again[jui_frame_node_cap];
    SdkSize flow[jui_frame_node_cap];
    JuiMarks marks;
    uint32_t current;
    uint32_t beside;
    uint32_t nodes;
    JuiDraw draws[jui_draw_cap];
    uint32_t draw_count;
    JuiWays ways;
    uint8_t text[jui_frame_text_bytes + jui_notice_text_bytes];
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
    uint32_t rows_count;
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
    uint32_t crowd;
    bool crowded;
    bool ahead; bool tooltip_seen;
    uint32_t losses;
    JuiLoss loss[jui_limit_count];
    uint64_t digest;
    uint64_t unread;
    bool applied;
    SdkPoint points[jui_point_cap];
    uint32_t point_count;
    uint32_t editor_node;
    uint32_t editor_flags;
    uint32_t escape_node;
    uint32_t shows;
    bool overlay_wanted;
    uint32_t editor_style;
    uint32_t shift_node;
    uint32_t shift_slot;
    uint32_t text_shift;
    SdkPoint editor_point;
    bool editor_changed;
    JuiRect caret_rect;
    uint8_t masked[jui_frame_node_cap];
    uint32_t text_editors[jui_frame_node_cap / jui_frame_hidden_bits];
    JuiSelectionMark selections[jui_selection_cap];
    uint32_t selection_count;
    uint32_t open_node, open_slot;
    JuiShortcut shortcuts[jui_shortcut_cap];
    uint32_t shortcut_count;
    uint32_t text_evals;
    JuiGutter gutters[jui_scroll_cap];
    uint32_t gutter_count;
    JuiHeading heading;
    uint32_t own_node;
    SdkSize own_box;
    uint32_t own_height; uint32_t target_floor; uint32_t gone_from, gone_index;
} JuiFrame;

typedef struct {
    uint32_t length;
    uint32_t row;
    uint32_t item;
} JuiEditNoted;

enum {
    jui_focus_pointed = 0,
    jui_focus_shown = 1,
    jui_focus_opened = 2,
    jui_focus_unseen = 3
};

typedef struct {
    uint32_t row, item, within_row, within_item;
    uint32_t list;
    uint32_t index;
    uint32_t caret;
    uint32_t anchor;
    uint32_t hover_row;
    uint32_t hover_item;
    SdkPoint hover_at;
    uint8_t keyboard;
    bool finger;
    bool muted;
    bool was_shown;
    uint32_t slot;
    uint32_t compose_start;
    uint32_t compose_end;
    uint32_t compose_over;
    uint32_t cut_row;
    uint32_t cut_item;
    uint32_t cut_text;
    uint32_t clicks;
    uint64_t click_time;
    SdkPoint click_point;
    uint32_t click_row;
    bool selecting;
    bool select_all;
    uint8_t caret_reveal;
    bool by_tab;
    uint16_t tab_pending, caret_column;
    uint64_t order;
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
    SdkPoint caret_inside;
    uint32_t flags;
} JuiEditState;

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
    uint32_t notice_height;
    JuiNotice notices[jui_surface_cap];
    JuiTold told;
    uint32_t scale;
    uint64_t wall;
    uint32_t input_cause;
    uint32_t history_dropped;
    bool input_unsettled;
    bool activating;
    bool key_repeated;
    bool data_unsettled;
    bool tree_unsettled;
    bool text_refused;
    bool call_fixed;
    bool call_unheld;
    uint8_t history_mode;
    bool hover_pane;
    uint32_t input_modifiers;
    uint8_t edit[jui_edit_bytes];
    JuiEditNoted edit_noted;
    _Alignas(8) uint8_t local[jui_local_bytes];
    uint8_t payload[jui_payload_bytes];
    JuiWindowReport windows[jui_window_cap];
    uint32_t windows_asked;
    uint64_t action_digest[jui_action_digest_cap];
    uint32_t action_count;
    uint32_t lost_acts;
    JuiSent sent;
    JuiSentNow sent_now;
    uint32_t say_next;
    uint32_t protocol_sequence;
    uint32_t answered;
    uint32_t content_revision;
    RecordsViewport viewport_record;
    RecordsPreferences preferences_record;
    JuiDrag drag;
    JuiVelocity drag_samples;
    uint64_t clock;
    const SdkPackage *call_package;
    uint32_t call_catalog;
    uint32_t call_node;
    uint32_t call_slot;
    JuiOpenOverlay open[jui_overlay_cap];
    uint32_t open_count;
    uint32_t open_sequence;
    uint32_t builds;
    bool overlay_evicted;
    JuiHolds holds;
    JuiScope scopes[jui_scope_cap];
    uint32_t scope_count;
    JuiPress press;
    JuiPress acted;
    JuiPressEffect effect;
    uint64_t wake_at;
    uint32_t requests;
    uint8_t clip[jui_edit_bytes];
    uint32_t clip_length;
    JuiHostCalls calls;
    JuiHistory history;
    JuiTyped typed;
    uint32_t primary_modifier;
    JuiItemStates item_states;
    JuiTried tried;
    JuiLocalTexts local_texts;
    JuiLogs logs;
    JuiShown shown;
    JuiMeant meant;
    JuiAwaits awaits;
} JuiEngine;

void jui_frame_enter(JuiEngine *engine);
void jui_frame_content_changed(JuiEngine *engine);
void jui_frame_record_applied(JuiEngine *engine, uint32_t kind);
void jui_frame_awaits_written(JuiEngine *engine, const void *view, uint32_t kind);
void jui_frame_awaits_forget(JuiEngine *engine, uint32_t surface, uint32_t component);
void jui_frame_awaits_moved(JuiEngine *engine, const JuiDefinition *definition);
__attribute__((warn_unused_result)) JuiEngine *jui_frame_call_open(JuiEngine *engine);
void jui_frame_call_close(JuiEngine *outer);
__attribute__((warn_unused_result)) bool jui_frame_holds(uint32_t node, uint32_t slot, int64_t most);
__attribute__((warn_unused_result)) JuiApplyStatus jui_frame_data_write(JuiEngine *engine, const RecordsDataWrite *record);
__attribute__((warn_unused_result)) JuiApplyStatus jui_frame_data_put(JuiEngine *engine, uint32_t surface, JuiBytes path,
                                                                      const JuiScalar *value);
__attribute__((warn_unused_result)) JuiApplyStatus jui_frame_data_delete(JuiEngine *engine, const RecordsDataDelete *record);
__attribute__((warn_unused_result)) uint64_t jui_frame_digest(const JuiFrame *frame);
__attribute__((warn_unused_result)) JuiSpace jui_frame_payload(const JuiEngine *engine);
__attribute__((warn_unused_result)) bool jui_frame_send(JuiEngine *engine, uint32_t row, uint32_t length);
void jui_frame_say(JuiEngine *engine, uint32_t row, uint32_t kind);
void jui_told_line(JuiEngine *engine);
__attribute__((warn_unused_result)) JuiBytes jui_engine_outbox(const JuiEngine *engine);
__attribute__((warn_unused_result)) JuiSaveChunk jui_engine_save_take(JuiEngine *engine);
__attribute__((warn_unused_result)) JuiRouteChange jui_engine_route_take(const JuiEngine *engine);
__attribute__((warn_unused_result)) uint64_t jui_engine_action_digest(const JuiEngine *engine, uint32_t index);
__attribute__((warn_unused_result)) bool jui_frame_hidden(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_find(const JuiFrame *frame, uint32_t row, uint32_t item);
__attribute__((warn_unused_result)) uint32_t jui_frame_first_shown(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_disabled(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_unavailable(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_overlay_of(const JuiFrame *frame, uint32_t node);
void jui_frame_scrim(JuiEngine *engine, uint32_t node, uint32_t missing);
void jui_frame_overlay_panel(JuiEngine *engine, uint32_t overlay);
__attribute__((warn_unused_result)) uint32_t jui_frame_owner(const JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) bool jui_frame_within(const JuiFrame *frame, uint32_t node, uint32_t ancestor);
void jui_frame_hide(JuiFrame *frame, uint32_t node);
__attribute__((warn_unused_result)) uint32_t jui_frame_row_width(const JuiFrame *frame, uint32_t node);
void jui_frame_row_shares(JuiFrame *frame, uint32_t node, bool fits);
void jui_engine_outbox_clear(JuiEngine *engine);
__attribute__((warn_unused_result)) JuiBytes jui_frame_text(const JuiFrame *frame, uint32_t offset, uint32_t length);
__attribute__((warn_unused_result)) JuiBytes jui_frame_words(const JuiFrame *frame, const JuiDraw *draw);
__attribute__((warn_unused_result)) JuiBytes jui_engine_draw_text(const JuiEngine *engine, const JuiDraw *draw);
__attribute__((warn_unused_result)) JuiBytes jui_frame_selection(JuiEngine *engine);
#include "core/frame/editing.h"
#include "core/frame/names.h"
#include "core/frame/scroll.h"
#include "core/frame/selection.h"

#endif
