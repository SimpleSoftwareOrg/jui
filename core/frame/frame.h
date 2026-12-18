#ifndef JUI_CORE_FRAME_FRAME_H
#define JUI_CORE_FRAME_FRAME_H

#include <stdbool.h>
#include <stdint.h>

#include "core/data/data.h"
#include "core/expr/expr.h"
#include "core/sdk/sdk.h"
#include "core/tables/tables.h"

enum {
    jui_frame_node_cap = 2048,
    jui_frame_level_cap = 64,
    jui_draw_cap = 2048,
    jui_frame_text_bytes = 16384,
    jui_target_cap = 512,
    jui_clip_cap = 128,
    jui_a11y_cap = 512,
    jui_list_window = 48,
    jui_outbox_bytes = 4096,
    jui_edit_bytes = 1024,
    jui_placeholder_width = 160,
    jui_record_header_bytes = 16
};

typedef enum {
    jui_record_create_surface = 1,
    jui_record_update_component = 2,
    jui_record_update_data = 3,
    jui_record_delete_surface = 4,
    jui_record_pointer = 16,
    jui_record_key = 17,
    jui_record_text = 18,
    jui_record_resize = 19,
    jui_record_tick = 20,
    jui_record_action = 32
} JuiRecordKind;

typedef enum {
    jui_pointer_down = 0,
    jui_pointer_up = 1,
    jui_pointer_move = 2,
    jui_pointer_scroll = 3
} JuiPointerPhase;

typedef enum {
    jui_apply_ok,
    jui_apply_malformed,
    jui_apply_unknown_kind,
    jui_apply_integrity,
    jui_apply_catalog,
    jui_apply_data,
    jui_apply_full
} JuiApplyStatus;

typedef enum {
    jui_draw_rect = 1,
    jui_draw_text = 2,
    jui_draw_icon = 3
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
    uint32_t text_offset;
    uint32_t text_length;
} JuiA11y;

typedef struct {
    uint32_t row[jui_frame_node_cap];
    uint32_t context[jui_frame_node_cap];
    uint32_t parent[jui_frame_node_cap];
    uint32_t first[jui_frame_node_cap];
    uint32_t count[jui_frame_node_cap];
    uint32_t item[jui_frame_node_cap];
    uint32_t clip[jui_frame_node_cap];
    uint32_t inner[jui_frame_node_cap];
    uint32_t shift[jui_frame_node_cap];
    SdkSize max[jui_frame_node_cap];
    SdkSize size[jui_frame_node_cap];
    SdkPoint point[jui_frame_node_cap];
    uint32_t depth[jui_frame_node_cap];
    uint32_t current;
    uint32_t nodes;
    JuiDraw draws[jui_draw_cap];
    uint32_t draw_count;
    uint8_t text[jui_frame_text_bytes];
    uint32_t text_used;
    JuiRect clips[jui_clip_cap];
    uint32_t clip_count;
    JuiTarget targets[jui_target_cap];
    uint32_t target_count;
    JuiA11y a11y[jui_a11y_cap];
    uint32_t a11y_count;
    uint32_t refused;
    uint32_t digest;
} JuiFrame;

typedef struct {
    uint32_t row;
    uint32_t item;
    uint32_t caret;
    uint32_t anchor;
    uint32_t pressed_row;
} JuiFocus;

typedef struct {
    JuiTables tables;
    JuiData data;
    JuiExpr expr;
    JuiFrame frame;
    JuiFocus focus;
    uint8_t outbox[jui_outbox_bytes];
    uint32_t outbox_used;
    uint32_t outbox_sequence;
    uint32_t surface;
    SdkSize viewport;
    uint32_t clock_low;
    uint32_t clock_high;
    uint32_t input_cause;
    uint8_t edit[jui_edit_bytes];
    uint8_t encoded[jui_edit_bytes + jui_record_header_bytes];
} JuiEngine;

void jui_frame_enter(JuiEngine *engine);
uint32_t jui_frame_digest(const JuiFrame *frame);
JuiBytes jui_engine_outbox(const JuiEngine *engine);
void jui_engine_outbox_clear(JuiEngine *engine);
JuiBytes jui_engine_draw_text(const JuiEngine *engine, const JuiDraw *draw);

#endif
