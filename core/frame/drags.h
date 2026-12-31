#ifndef JUI_CORE_FRAME_DRAGS_H
#define JUI_CORE_FRAME_DRAGS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/frame/states.h"
#include "core/sdk/sdk.h"

enum {
    jui_reveal_none,
    jui_reveal_caret,
    jui_reveal_field,
    jui_reveal_turn
};

enum { jui_drag_area_cap = 32 };

typedef struct {
    uint32_t node;
    uint32_t row;
    uint32_t item;
    SdkPoint point;
    SdkSize size;
} JuiDragArea;

typedef struct {
    JuiDragArea items[jui_drag_area_cap];
    uint32_t count;
} JuiDragAreas;

typedef struct {
    bool armed;
    bool active;
    SdkPoint start;
    int32_t used;
} JuiPan;

typedef struct {
    JuiPlace place;
    uint32_t axis;
    uint32_t start;
    uint32_t start_offset;
    uint32_t last;
    int32_t start_raw;
    int32_t last_raw;
    int32_t start_sub;
    int32_t last_sub;
    int32_t pan_raw_x;
    int32_t pan_raw_y;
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
    int32_t rest;
    uint32_t speed;
    int32_t travel;
    uint32_t carried;
    bool carried_forward;
    bool springing;
    bool held;
    bool hovering;
    uint32_t spring_age;
    int64_t spring_place;
    int64_t spring_speed;
    bool thumb;
    bool undecided;
    bool bar_across;
    int32_t grab;
    JuiPlace bar;
    bool bar_hold;
    uint64_t bar_hold_at;
    bool bar_seen;
    uint32_t told;
    JuiPlace moved;
    uint64_t moved_at;
    uint64_t shown_at;
    SdkPoint mouse;
    bool mouse_known;
    bool hover_again;
    uint64_t hover_due;
    JuiPan pan;
    JuiPlace bar_was;
    uint32_t bar_wide_at;
    uint32_t bar_wide_share;
    bool bar_was_across;
    bool bar_wide;
    bool bar_wide_moving;
    uint32_t follows;
} JuiDrag;

#endif
