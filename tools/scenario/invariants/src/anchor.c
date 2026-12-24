#include "pass.h"

static bool opens_by_itself(const Pass *pass, const JuiA11y *entry) {
    bool around = entry->role == sdk_role_menu || entry->role == sdk_role_group;
    return around && (entry->flags & sdk_a11y_has_expanded) != 0 && pass_target(pass->frame, entry->node);
}

static bool words_only(const JuiFrame *frame, uint32_t anchor) {
    bool words = false;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        uint32_t node = frame->draws[i].node;
        if (node != anchor && !pass_encloses(frame, anchor, node)) {
            continue;
        }
        if (!pass_words(&frame->draws[i])) {
            return false;
        }
        words = true;
    }
    return words;
}

void rule_anchor(const Pass *pass) {
    const JuiFrame *frame = pass->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        const JuiA11y *entry = &frame->a11y[i];
        if (!opens_by_itself(pass, entry) || jui_frame_hidden(frame, entry->node) || frame->count[entry->node] == 0) {
            continue;
        }
        if (words_only(frame, frame->first[entry->node])) {
            pass_found(pass, "anchor_looks_pressable", entry->node, 0);
        }
    }
}
