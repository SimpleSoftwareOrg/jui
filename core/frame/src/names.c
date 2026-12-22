#include "context.h"

static bool takes_focus(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->target_count; i++) {
        if (frame->targets[i].node == node) {
            return true;
        }
    }
    return false;
}

static bool described(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->description_count; i++) {
        if (frame->descriptions[i].node == node && frame->descriptions[i].length > 0) {
            return true;
        }
    }
    return false;
}

static bool names_trigger(uint32_t role) {
    return role == sdk_role_menu || role == sdk_role_group;
}

static bool visible_text(const JuiFrame *frame, const JuiA11y *entry, uint32_t trigger) {
    bool shown = (entry->flags & sdk_a11y_hidden) == 0 && !jui_frame_hidden(frame, entry->node);
    return shown && entry->text_length > 0 && jui_frame_within(frame, entry->node, trigger);
}

static const JuiA11y *trigger_name(const JuiFrame *frame, uint32_t node) {
    if (frame->count[node] == 0) {
        return 0;
    }
    uint32_t trigger = frame->first[node];
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        if (visible_text(frame, &frame->a11y[i], trigger)) {
            return &frame->a11y[i];
        }
    }
    return 0;
}

static bool unnamed(const JuiFrame *frame, const JuiA11y *entry) {
    bool bare = entry->text_length == 0 && names_trigger(entry->role);
    return bare && !described(frame, entry->node) && takes_focus(frame, entry->node);
}

void jui_frame_name_stops(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        JuiA11y *entry = &frame->a11y[i];
        const JuiA11y *source = unnamed(frame, entry) ? trigger_name(frame, entry->node) : 0;
        if (source != 0) {
            entry->text_offset = source->text_offset;
            entry->text_length = source->text_length;
            entry->flags |= source->flags & sdk_a11y_shortened;
        }
    }
}
