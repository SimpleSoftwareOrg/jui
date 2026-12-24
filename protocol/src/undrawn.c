#include <string.h>

#include "protocol/src/answer.h"

static const char *const undrawn_types[] = {
    "StateRow",

    "Badge",

    "PaceBar",

    "Sparkline",

    "TreeList",

    "Palette",

    "MoveList",

    "DiffView",

    "Spans",

    "StepMap",

    "MarkLayer",

    "Compare",
};

bool type_is_undrawn(const char *type) {
    for (uint32_t i = 0; i < sizeof undrawn_types / sizeof undrawn_types[0]; i++) {
        if (strcmp(undrawn_types[i], type) == 0) {
            return true;
        }
    }
    return false;
}
