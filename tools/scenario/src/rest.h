#ifndef JUI_TOOLS_SCENARIO_SRC_REST_H
#define JUI_TOOLS_SCENARIO_SRC_REST_H

#include <stdbool.h>
#include <stdint.h>

#include "core/engine/engine.h"

enum { rest_windows = 2, rest_seconds = 10 };

typedef struct {
    uint32_t turns;
    uint32_t drawn;
    uint32_t most;
} RestWindow;

typedef struct {
    RestWindow windows[rest_windows];
    const char *cause;
    uint64_t still_after;
    uint64_t next;
} Rest;

const char *rest_cause(const JuiEngine *engine);
Rest rest_measure(JuiEngine *engine);

#endif
