#ifndef JUI_TOOLS_SCENARIO_INVARIANTS_INVARIANTS_H
#define JUI_TOOLS_SCENARIO_INVARIANTS_INVARIANTS_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"

enum {
    invariant_pressed_exclusive = 0,
    invariant_focused_exclusive = 1,
    invariant_single_select = 2,
    invariant_one_line = 3,
    invariant_paint_semantics = 4,
    invariant_focus_visible = 5,
    invariant_hover_exclusive = 6,
    invariant_accessible_name = 7,
    invariant_target_size = 8,
    invariant_thumb_under_pointer = 9,
    invariant_target_reachable = 10,
    invariant_press_feedback = 11,
    invariant_rule_count = 12,
    invariant_found_cap = 256,
    invariant_seen_cap = 1024,
    invariant_touch = 1,
    invariant_phone = 2,
    invariant_reach = 4
};

typedef struct {
    uint32_t rule;
    uint32_t slot;
    uint32_t item;
    uint32_t detail;
} InvariantFound;

typedef struct {
    uint32_t options;
    uint32_t frames;
    uint32_t cause;
    bool focus_moved;
    uint32_t focus_row;
    uint32_t focus_item;
    InvariantFound found[invariant_found_cap];
    uint32_t found_count;
    InvariantFound seen[invariant_seen_cap];
    uint32_t seen_count;
    uint32_t broken;
} Invariants;

void invariants_start(Invariants *checks, uint32_t options);
void invariants_note(Invariants *checks, JuiBytes record);
uint32_t invariants_frame(Invariants *checks, JuiEngine *engine);
const char *invariants_rule(uint32_t rule);

#endif
