#include "parts.h"

bool openers_due(const JuiEngine *engine) {
    return engine->scope_count > 0 && engine->scopes[engine->scope_count - 1].trap == jui_scope_back;
}

void opener_alone(JuiEngine *engine, uint32_t row, uint32_t item) {
    engine->focus.row = row;
    engine->focus.item = item;
    engine->focus.keyboard = jui_focus_opened;
}

bool openers_settle(JuiEngine *engine, uint32_t index) {
    const JuiFrame *frame = &engine->frame;
    JuiScope *scope = &engine->scopes[index];
    bool back = scope->trap == jui_scope_back;
    uint32_t page = jui_frame_find(frame, scope->row, scope->item);
    uint32_t held = jui_frame_find(frame, engine->focus.row, engine->focus.item);
    bool hidden = !back && jui_frame_hidden(frame, page);
    if (hidden || page == jui_row_none || (held != jui_row_none && !jui_frame_hidden(frame, held))) {
        return !hidden;
    }
    if (back) {
        opener_alone(engine, scope->row, scope->item);
        return true;
    }
    scope_return(engine, scope);
    engine->focus.muted = engine->focus.finger;
    scope->trap = jui_scope_back;
    engine->scope_count = index + 1;
    return false;
}

__attribute__((minsize)) void openers_leave(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t page = jui_frame_find(frame, engine->focus.row, engine->focus.item);
    if (!jui_frame_hidden(frame, page)) {
        return;
    }
    while (jui_frame_hidden(frame, frame->parent[page])) {
        page = frame->parent[page];
    }
    (void)scope_add(engine, frame->row[page], frame->item[page], jui_scope_page);
}
