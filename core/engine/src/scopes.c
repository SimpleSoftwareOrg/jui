#include "parts.h"

enum {
    scope_notice = 2
};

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

static void close_scope(JuiEngine *engine, uint32_t index) {
    const JuiScope *scope = &engine->scopes[index];
    if (parts_focused_node(engine) == jui_row_none) {
        engine->focus.row = scope->opener_row;
        engine->focus.item = scope->opener_item;
        engine->focus.keyboard = engine->focus.keyboard == jui_focus_shown ? jui_focus_shown : jui_focus_pointed;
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
    uint32_t first = input_first_within(engine, mark->node);
    bool alone = first == jui_row_none;
    if (alone && mark->trap == 0) {
        return;
    }
    input_focus_target(engine, first);
    engine->focus.row = alone ? scope.row : engine->focus.row;
    engine->focus.item = alone ? scope.item : engine->focus.item;
    engine->focus.keyboard = engine->focus.keyboard == jui_focus_shown && !alone ? jui_focus_shown : jui_focus_opened;
}

static bool on_notice(const JuiFrame *frame, uint32_t index) {
    uint32_t owner = index < frame->target_count ? jui_frame_owner(frame, frame->targets[index].node) : jui_overlay_cap;
    return owner < jui_overlay_cap && frame->overlays[owner].layer == sdk_overlay_toast;
}

void scopes_notice(JuiEngine *engine, const JuiTarget *target) {
    const JuiFocus *focus = &engine->focus;
    JuiScope scope = {target->row, target->item, focus->row, focus->item, scope_notice};
    if (!on_notice(&engine->frame, parts_target_of(&engine->frame, target->row, target->item))) {
        return;
    }
    JuiScope *last = engine->scope_count > 0 ? &engine->scopes[engine->scope_count - 1] : 0;
    if (last != 0 && last->trap == scope_notice) {
        last->row = target->row;
        last->item = target->item;
    } else if (engine->scope_count < jui_scope_cap) {
        engine->scopes[engine->scope_count] = scope;
        engine->scope_count++;
    }
}

static bool scope_ended(const JuiEngine *engine, const JuiScope *scope) {
    if (scope->trap == scope_notice) {
        return parts_focused_node(engine) == jui_row_none || engine->focus.row != scope->row || engine->focus.item != scope->item;
    }
    return mark_of(&engine->frame, scope->row, scope->item) == jui_scope_cap;
}

void scopes_settle(JuiEngine *engine) {
    for (uint32_t i = engine->scope_count; i > 0; i--) {
        if (scope_ended(engine, &engine->scopes[i - 1])) {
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

static bool beside(const JuiFrame *frame, uint32_t node, uint32_t marked) {
    uint32_t owner = jui_frame_owner(frame, node);
    return jui_frame_within(frame, node, marked) || (owner < jui_overlay_cap && owner == jui_frame_owner(frame, marked));
}

uint32_t scopes_left_by_tab(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = engine->scope_count; i > 0; i--) {
        const JuiScope *scope = &engine->scopes[i - 1];
        uint32_t mark = mark_of(frame, scope->row, scope->item);
        if (mark < jui_scope_cap && beside(frame, node, frame->scope_marks[mark].node)) {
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
