#ifndef JUI_TOOLS_SCENARIO_INVARIANTS_INVARIANTS_H
#define JUI_TOOLS_SCENARIO_INVARIANTS_INVARIANTS_H

#include <stdint.h>

#include "core/engine/engine.h"

enum {
    invariant_one_pressed = 1,
    invariant_one_focused = 2,
    invariant_one_selected = 4,
    invariant_one_line = 8,
    invariant_caret_inside = 16
};

uint32_t invariants_broken(const JuiEngine *engine);
const char *invariants_name(uint32_t broken);

#endif
