#include "context.h"

#include "core/frame/names.h"

uint32_t context_share_name_raw(const uint8_t *bytes, uint32_t name_length, uint32_t *offset, uint32_t *length) {
    *offset = context_share_text_raw(bytes, name_length);
    *length = context_engine()->frame.text_used - *offset;
    return *length < name_length ? sdk_a11y_shortened : 0;
}

uint32_t context_keep_name(uint32_t node, uint32_t slot, uint32_t *offset, uint32_t *length) {
    JuiEngine *engine = context_engine();
    uint32_t calls = engine->routing.book.clock_now;
    JuiBytes name = slot != sdk_slot_count ? context_text(node, slot) : (JuiBytes){0, 0};
    bool again = (slot & sdk_option_slot_mask) < sdk_slot_count && calls == engine->routing.book.clock_now;
    if (name.length == 0 || !again || context_kept_last(name)) {
        return context_share_name(name, offset, length);
    }
    engine->frame.unread = jui_bytes_mix(engine->frame.unread, name);
    *offset = slot;
    *length = jui_name_unread;
    return 0;
}

JuiBytes jui_frame_name(JuiEngine *engine, uint32_t node, uint32_t offset, uint32_t length) {
    jui_frame_enter(engine);
    return length == jui_name_unread ? context_text(node, offset) : (JuiBytes){engine->frame.text + offset, length};
}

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
    return role == sdk_role_menu || role == sdk_role_group || role == sdk_role_dialog;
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

static void take_name(JuiEngine *engine, JuiA11y *entry, const JuiA11y *source) {
    JuiBytes name = jui_frame_name(engine, source->node, source->text_offset, source->text_length);
    entry->flags |= source->flags & sdk_a11y_shortened;
    entry->flags |= context_share_name(name, &entry->text_offset, &entry->text_length);
}

void jui_frame_name_stops(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        JuiA11y *entry = &frame->a11y[i];
        const JuiA11y *source = unnamed(frame, entry) ? trigger_name(frame, entry->node) : 0;
        if (source != 0) {
            take_name(engine, entry, source);
        }
    }
}

JuiBytes jui_engine_draw_text(const JuiEngine *engine, const JuiDraw *draw) {
    return draw->kind == jui_draw_rect ? (JuiBytes){0, 0} : jui_frame_words(&engine->frame, draw);
}
