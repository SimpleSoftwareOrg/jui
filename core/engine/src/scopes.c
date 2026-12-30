#include "parts.h"

#include <string.h>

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

__attribute__((noinline, minsize)) void scope_drop(JuiEngine *engine, uint32_t index) {
    engine->scope_count--;
    memmove(&engine->scopes[index], &engine->scopes[index + 1], (engine->scope_count - index) * sizeof engine->scopes[0]);
}

__attribute__((minsize)) bool scope_add(JuiEngine *engine, uint32_t row, uint32_t item, uint32_t trap) {
    const JuiFocus *focus = &engine->focus;
    for (uint32_t i = 0; engine->scope_count >= jui_scope_cap && i < jui_scope_cap; i++) {
        if (engine->scopes[i].trap == jui_scope_page) {
            scope_drop(engine, i);
        }
    }
    if (engine->scope_count >= jui_scope_cap) {
        return false;
    }
    engine->scopes[engine->scope_count] = (JuiScope){row, item, focus->row, focus->item, trap, focus->list, focus->index, focus->caret, focus->anchor};
    engine->scope_count++;
    return true;
}

void scope_return(JuiEngine *engine, const JuiScope *scope) {
    JuiFocus *focus = &engine->focus;
    focus->row = scope->opener_row;
    focus->item = scope->opener_item;
    focus->list = scope->list;
    focus->index = scope->index;
    focus->keyboard = focus->keyboard == jui_focus_shown ? jui_focus_shown : jui_focus_pointed;
    focus->caret = scope->caret;
    focus->anchor = scope->anchor;
    focus->caret_column = 0;
    focus->select_all = false;
}

__attribute__((minsize)) static void close_scope(JuiEngine *engine, uint32_t index) {
    const JuiScope *scope = &engine->scopes[index];
    if (scope->trap < jui_scope_page && parts_focused_node(engine) == jui_row_none) {
        scope_return(engine, scope);
    }
    scope_drop(engine, index);
}

__attribute__((minsize)) static void open_scope(JuiEngine *engine, const JuiScopeMark *mark) {
    uint32_t row = engine->frame.row[mark->node];
    uint32_t item = engine->frame.item[mark->node];
    if (!scope_add(engine, row, item, mark->trap)) {
        engine->frame.refused++;
        return;
    }
    uint32_t first = input_first_within(engine, mark->node, false);
    bool alone = first == jui_row_none;
    if (alone && mark->trap == 0) {
        return;
    }
    input_focus_target(engine, first);
    engine->focus.row = alone ? row : engine->focus.row;
    engine->focus.item = alone ? item : engine->focus.item;
    engine->focus.keyboard = engine->focus.keyboard == jui_focus_shown && !alone ? jui_focus_shown : jui_focus_opened;
}

static bool on_notice(const JuiFrame *frame, uint32_t index) {
    uint32_t owner = index < frame->target_count ? jui_frame_owner(frame, frame->targets[index].node) : jui_overlay_cap;
    return owner < jui_overlay_cap && frame->overlays[owner].layer == sdk_overlay_toast;
}

__attribute__((minsize)) void scopes_notice(JuiEngine *engine, const JuiTarget *target) {
    if (!on_notice(&engine->frame, parts_target_of(&engine->frame, target->row, target->item))) {
        return;
    }
    JuiScope *last = engine->scope_count > 0 ? &engine->scopes[engine->scope_count - 1] : 0;
    if (last != 0 && last->trap == jui_scope_notice) {
        last->row = target->row;
        last->item = target->item;
    } else {
        (void)scope_add(engine, target->row, target->item, jui_scope_notice);
    }
}

static bool scope_ended(JuiEngine *engine, uint32_t index) {
    const JuiScope *scope = &engine->scopes[index];
    if (scope->trap >= jui_scope_page) {
        return openers_settle(engine, index);
    }
    if (scope->trap == jui_scope_notice) {
        return parts_focused_node(engine) == jui_row_none || engine->focus.row != scope->row || engine->focus.item != scope->item;
    }
    return mark_of(&engine->frame, scope->row, scope->item) == jui_scope_cap;
}

void scopes_settle(JuiEngine *engine) {
    for (uint32_t i = engine->scope_count; i > 0; i--) {
        if (scope_ended(engine, i - 1)) {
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

bool scopes_beside(const JuiFrame *frame, uint32_t node, uint32_t marked) {
    uint32_t owner = jui_frame_owner(frame, node);
    return jui_frame_within(frame, node, marked) || (owner < jui_overlay_cap && owner == jui_frame_owner(frame, marked));
}

static bool around_text(const JuiEngine *engine, uint32_t node, uint32_t mark) {
    const JuiFrame *frame = &engine->frame;
    uint32_t owner = jui_frame_owner(frame, mark);
    return owner < jui_overlay_cap && jui_frame_within(frame, node, frame->overlays[owner].caller) && input_first_within(engine, mark, false) == jui_row_none;
}

static JuiLeft left_scope(const JuiFrame *frame, const JuiScope *scope, uint32_t mark) {
    uint32_t owner = jui_frame_owner(frame, mark);
    uint32_t opener = parts_target_of(frame, scope->opener_row, scope->opener_item);
    if (owner >= jui_overlay_cap) {
        return (JuiLeft){mark, jui_row_none, opener, true};
    }
    return (JuiLeft){mark, frame->overlays[owner].caller, opener, frame->overlays[owner].node != mark};
}

void scopes_left_by_tab(const JuiEngine *engine, uint32_t node, JuiLeft *left) {
    const JuiFrame *frame = &engine->frame;
    JuiLeft none = {jui_row_none, jui_row_none, jui_row_none, false};
    *left = none;
    for (uint32_t i = node < frame->nodes ? engine->scope_count : 0; i > 0; i--) {
        const JuiScope *scope = &engine->scopes[i - 1];
        uint32_t mark = mark_of(frame, scope->row, scope->item);
        uint32_t marked = mark < jui_scope_cap ? frame->scope_marks[mark].node : jui_row_none;
        if (marked != jui_row_none && (scopes_beside(frame, node, marked) || (scope->trap == 0 && around_text(engine, node, marked)))) {
            if (scope->trap == 0) {
                *left = left_scope(frame, scope, marked);
            }
            return;
        }
    }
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
