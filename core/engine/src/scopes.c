#include "parts.h"

static uint32_t mark_of(const JuiFrame *frame, uint32_t row, uint32_t item) {
    for (uint32_t i = 0; i < frame->scope_mark_count; i++) {
        uint32_t node = frame->scope_marks[i].node;
        if (frame->row[node] == row && frame->item[node] == item && !jui_frame_hidden(frame, node)) {
            return i;
        }
    }
    return jui_scope_cap;
}

static uint32_t scope_of(const JuiEngine *engine, uint32_t node) {
    for (uint32_t i = 0; i < engine->scope_count; i++) {
        if (engine->scopes[i].row == engine->frame.row[node] && engine->scopes[i].item == engine->frame.item[node]) {
            return i;
        }
    }
    return jui_scope_cap;
}

static bool focus_lost(const JuiEngine *engine) {
    for (uint32_t i = 0; i < engine->frame.target_count; i++) {
        if (engine->frame.targets[i].row == engine->focus.row && engine->frame.targets[i].item == engine->focus.item) {
            return false;
        }
    }
    return true;
}

static void close_scope(JuiEngine *engine, uint32_t index) {
    const JuiScope *scope = &engine->scopes[index];
    if (focus_lost(engine)) {
        engine->focus.row = scope->opener_row;
        engine->focus.item = scope->opener_item;
        engine->focus.caret = 0;
        engine->focus.anchor = 0;
    }
    for (uint32_t i = index; i + 1 < engine->scope_count; i++) {
        engine->scopes[i] = engine->scopes[i + 1];
    }
    engine->scope_count--;
}

static void open_scope(JuiEngine *engine, const JuiScopeMark *mark) {
    if (engine->scope_count >= jui_scope_cap) {
        engine->frame.refused++;
        return;
    }
    JuiScope scope = {engine->frame.row[mark->node], engine->frame.item[mark->node], engine->focus.row, engine->focus.item, mark->trap};
    engine->scopes[engine->scope_count] = scope;
    engine->scope_count++;
    input_focus_target(engine, input_first_within(engine, mark->node));
}

void scopes_settle(JuiEngine *engine) {
    for (uint32_t i = engine->scope_count; i > 0; i--) {
        if (mark_of(&engine->frame, engine->scopes[i - 1].row, engine->scopes[i - 1].item) == jui_scope_cap) {
            close_scope(engine, i - 1);
        }
    }
    for (uint32_t i = 0; i < engine->frame.scope_mark_count; i++) {
        const JuiScopeMark *mark = &engine->frame.scope_marks[i];
        if (!jui_frame_hidden(&engine->frame, mark->node) && scope_of(engine, mark->node) == jui_scope_cap) {
            open_scope(engine, mark);
        }
    }
}

uint32_t scopes_left_by_tab(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = engine->scope_count; i > 0; i--) {
        const JuiScope *scope = &engine->scopes[i - 1];
        uint32_t mark = mark_of(frame, scope->row, scope->item);
        if (mark < jui_scope_cap && jui_frame_within(frame, node, frame->scope_marks[mark].node)) {
            return scope->trap == 0 ? i - 1 : jui_scope_cap;
        }
    }
    return jui_scope_cap;
}

bool scopes_allow(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = engine->scope_count; i > 0; i--) {
        const JuiScope *scope = &engine->scopes[i - 1];
        uint32_t mark = scope->trap != 0 ? mark_of(frame, scope->row, scope->item) : jui_scope_cap;
        if (mark < jui_scope_cap) {
            return jui_frame_within(frame, node, frame->scope_marks[mark].node);
        }
    }
    return true;
}
