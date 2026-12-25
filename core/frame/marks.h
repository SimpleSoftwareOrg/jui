#ifndef JUI_CORE_FRAME_MARKS_H
#define JUI_CORE_FRAME_MARKS_H

#ifdef JUI_FRAME_COST
#include "core/frame/caps.h"
#endif
#include <stdint.h>

enum {
    jui_mark_bits = 32,
#ifdef JUI_FRAME_COST
    jui_mark_words = (JUI_FRAME_NODE_CAP + jui_mark_bits - 1) / jui_mark_bits,
#else
    jui_mark_words = 16,
#endif
    jui_name_cap = 128,
    jui_child_state_cap = 32,
    jui_check_note_cap = 32
};

enum {
    jui_severity_error = 0,
    jui_severity_warning = 1,
    jui_severity_info = 2
};

enum {
    jui_pointed_by_role = 0,
    jui_pointed_nothing = 1,
    jui_pointed_press = 2,
    jui_pointed_text = 3
};

enum {
    jui_asks_quiet = 1,
    jui_asks_missing = 2,
    jui_asks_form = 4,
    jui_asks_mending = 8,
    jui_asks_filled = 16,
    jui_asks_hinted = 32,
    jui_asks_pair = 64,
    jui_asks_free = 128
};

typedef struct {
    uint32_t node;
    uint32_t source;
    uint32_t slot;
    uint32_t flags;
    uint32_t hint_source;
    uint32_t hint_slot;
    uint32_t format_offset;
    uint32_t format_length;
} JuiNameFrom;

typedef struct {
    uint32_t node;
    uint32_t flags;
} JuiChildState;

typedef struct {
    uint32_t node;
    uint32_t severity;
    uint32_t offset;
    uint32_t length;
} JuiCheckNote;

typedef struct {
    uint32_t disabled[jui_mark_words];
    uint32_t shortened[jui_mark_words];
    uint32_t anchors[jui_mark_words];
    uint32_t menus[jui_mark_words];
    uint32_t opening[jui_mark_words];
    uint32_t panes[jui_mark_words];
    uint32_t holders[jui_mark_words];
    uint8_t asks[jui_mark_words * jui_mark_bits];
    uint8_t values[jui_mark_words * jui_mark_bits];
    uint32_t pane_count;
    JuiNameFrom names[jui_name_cap];
    uint32_t name_count;
    JuiChildState child_states[jui_child_state_cap];
    uint32_t child_state_count;
    JuiCheckNote checks[jui_check_note_cap];
    uint32_t check_count;
    uint32_t pointed_node;
    uint32_t pointed_cursor;
} JuiMarks;

#endif
