#include "parts.h"

void tries_settle(JuiEngine *engine) {
    if (!engine->tried.waits) {
        return;
    }
    engine->tried.waits = false;
    frame_now(engine);
    engine->input_unsettled = true;
    uint32_t area = jui_frame_find(&engine->frame, engine->tried.area.row, engine->tried.area.item);
    uint32_t first = area != jui_row_none ? input_first_within(engine, area, true) : jui_row_none;
    if (first != jui_row_none) {
        engine->focus.keyboard = jui_focus_shown;
        input_focus_shown(engine, first);
    }
}
