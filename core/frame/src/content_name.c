#include "context.h"

static const uint8_t word_gap[] = {' '};

static bool named_by_content(uint32_t role) {
    bool control = role == sdk_role_button || role == sdk_role_link || role == sdk_role_tab;
    return control || role == sdk_role_menuitem || role == sdk_role_option || role == sdk_role_treeitem;
}

static bool inside(const JuiFrame *frame, uint32_t node, uint32_t ancestor) {
    for (uint32_t walked = frame->parent[node]; walked < frame->nodes; walked = frame->parent[walked]) {
        if (walked == ancestor) {
            return true;
        }
    }
    return false;
}

static void append_part(JuiFrame *frame, JuiA11y *entry, const JuiA11y *part) {
    JuiBytes text = {frame->text + part->text_offset, part->text_length};
    JuiBytes gap = {word_gap, entry->text_length > 0 ? sizeof word_gap : 0};
    entry->flags |= part->flags & sdk_a11y_shortened;
    if (gap.length + text.length > jui_frame_text_bytes - frame->text_used) {
        entry->flags |= sdk_a11y_shortened;
        frame->refused++;
        return;
    }
    (void)context_keep_text(gap);
    (void)context_keep_text(text);
    entry->text_length = frame->text_used - entry->text_offset;
}

static void gather(JuiFrame *frame, uint32_t index) {
    JuiA11y *entry = &frame->a11y[index];
    entry->text_offset = frame->text_used;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *part = &frame->a11y[i];
        bool hidden = (part->flags & sdk_a11y_hidden) != 0 || jui_frame_hidden(frame, part->node);
        bool shown = i != index && part->text_length > 0 && !hidden;
        if (shown && inside(frame, part->node, entry->node)) {
            append_part(frame, entry, part);
        }
    }
}

void jui_frame_name_from_content(JuiFrame *frame) {
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (frame->a11y[i].text_length == 0 && named_by_content(frame->a11y[i].role)) {
            gather(frame, i);
        }
    }
}
