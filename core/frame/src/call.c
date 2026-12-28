#include "context.h"

#include "rt/require.h"

static JuiEngine *call_engine;

JuiEngine *context_engine(void) {
    rigor_require(call_engine != 0);
    return call_engine;
}

void jui_frame_enter(JuiEngine *engine) {
    call_engine = engine;
}

JuiEngine *jui_frame_call_open(JuiEngine *engine) {
    JuiEngine *outer = call_engine;
    call_engine = engine;
    return outer;
}

void jui_frame_call_close(JuiEngine *outer) {
    if (call_engine != 0) {
        call_engine->awaits.sent_node = 0;
        call_engine->history_mode = context_history_none;
        call_engine->history_dropped = 0;
    }
    call_engine = outer;
}
