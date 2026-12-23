#include "parts.h"

static uint64_t sooner(uint64_t first, uint64_t second) {
    return first < second ? first : second;
}

uint64_t jui_engine_wake_at(const JuiEngine *engine) {
    if (engine->drag.gliding || engine->drag.springing) {
        return engine->clock;
    }
    uint64_t wake = engine->wake_at != 0 ? engine->wake_at : UINT64_MAX;
    if (engine->long_press.armed) {
        wake = sooner(wake, engine->long_press.down + jui_long_press_us);
    }
    if (engine->drag.bar_hold) {
        wake = sooner(wake, engine->drag.bar_hold_at);
    }
    return sooner(wake, jui_scroll_bar_wake(engine));
}

bool jui_engine_due(const JuiEngine *engine) {
    return jui_engine_wake_at(engine) <= engine->clock;
}
