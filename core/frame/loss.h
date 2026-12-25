#ifndef JUI_CORE_FRAME_LOSS_H
#define JUI_CORE_FRAME_LOSS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    jui_limit_components,
    jui_limit_draws,
    jui_limit_text,
    jui_limit_values,
    jui_limit_points,
    jui_limit_controls,
    jui_limit_scrolls,
    jui_limit_overlays,
    jui_limit_elements,
    jui_limit_names,
    jui_limit_descriptions,
    jui_limit_messages,
    jui_limit_action,
    jui_limit_shown,
    jui_limit_shortcuts = jui_limit_shown,
    jui_limit_marks,
    jui_limit_pictures,
    jui_limit_kept,
    jui_limit_parts,
    jui_limit_rows,
    jui_limit_count
} JuiLimit;

typedef struct {
    uint32_t row;
    uint32_t cap;
} JuiLoss;

typedef enum {
    jui_said_nothing,
    jui_said_too_long,
    jui_said_lost,
    jui_said_changed,
    jui_said_waiting,
    jui_said_count
} JuiSaid;

typedef struct {
    uint32_t told;
    uint32_t revision;
    uint8_t times;
    bool shown;
    bool trying;
    bool incomplete;
    uint8_t said;
    bool refused;
    bool sent;
} JuiNotice;

enum { jui_told_bytes = 256 };

typedef struct {
    uint32_t cause;
    uint32_t surface;
    uint32_t count;
    uint32_t length;
    uint8_t text[jui_told_bytes];
} JuiTold;

#endif
