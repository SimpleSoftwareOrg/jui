#include "pass.h"

static bool opened_scope(const JuiFrame *frame, const JuiEngine *engine, uint32_t node) {
    bool found = false;
    for (uint32_t i = 0; i < frame->scope_mark_count; i++) {
        found |= frame->scope_marks[i].node == node;
    }
    return found && engine->focus.keyboard == jui_focus_opened;
}

static bool may_have_focus(const JuiFrame *frame, const JuiEngine *engine, const JuiA11y *entry) {
    return opened_scope(frame, engine, entry->node) || pass_target(frame, entry->node) || (entry->flags & sdk_a11y_disabled) != 0;
}

static bool shown_in_tree(const JuiFrame *frame, const JuiEngine *engine) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        bool same = pass_node(frame, entry->node) && engine->focus.row == frame->row[entry->node] && engine->focus.item == frame->item[entry->node];
        bool shown = (entry->flags & sdk_a11y_hidden) == 0 && !jui_frame_hidden(frame, entry->node);
        if (same && shown && may_have_focus(frame, engine, entry)) {
            return true;
        }
    }
    return false;
}

void rule_focus_tree(const Pass *pass) {
    const JuiEngine *engine = pass->engine;
    if (engine->focus.row == jui_row_none || shown_in_tree(pass->frame, engine)) {
        return;
    }
    pass_found_at(pass, "focus_in_tree", (PassInstance){engine->focus.row, engine->focus.item}, 0);
}
