#include "context.h"

uint32_t jui_frame_overlay_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        if (frame->overlays[i].node == node) {
            return i;
        }
    }
    return jui_overlay_cap;
}

uint32_t jui_frame_owner(const JuiFrame *frame, uint32_t node) {
    for (uint32_t depth = 0; node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        uint32_t overlay = jui_frame_overlay_of(frame, node);
        if (overlay < jui_overlay_cap) {
            return overlay;
        }
        node = frame->parent[node];
    }
    return jui_overlay_cap;
}

bool jui_frame_within(const JuiFrame *frame, uint32_t node, uint32_t ancestor) {
    for (uint32_t depth = 0; node < frame->nodes && depth < jui_frame_level_cap; depth++) {
        if (node == ancestor) {
            return true;
        }
        node = frame->parent[node];
    }
    return false;
}

static void viewport_constraints(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    frame->max[node] = engine->viewport;
    for (uint32_t i = 0; i < frame->count[node]; i++) {
        frame->max[frame->first[node] + i] = engine->viewport;
    }
}

void sdk_overlay(SdkNode node, uint32_t layer) {
    JuiEngine *engine = context_engine();
    if (!context_node(node) || layer < sdk_overlay_modal || layer > sdk_overlay_toast) {
        return;
    }
    JuiFrame *frame = &engine->frame;
    if (jui_frame_overlay_of(frame, node) < jui_overlay_cap) {
        return;
    }
    if (frame->overlay_count >= jui_overlay_cap) {
        frame->refused++;
        return;
    }
    JuiOverlay overlay = {node, frame->current < frame->nodes ? frame->current : node, layer, 0};
    frame->overlays[frame->overlay_count] = overlay;
    frame->overlay_count++;
    viewport_constraints(engine, node);
}

void sdk_focus_scope(SdkNode node, uint32_t trap) {
    JuiFrame *frame = context_node(node) ? &context_engine()->frame : 0;
    if (frame == 0) {
        return;
    }
    if (frame->scope_mark_count >= jui_scope_cap) {
        frame->refused++;
        return;
    }
    frame->scope_marks[frame->scope_mark_count].node = node;
    frame->scope_marks[frame->scope_mark_count].trap = trap;
    frame->scope_mark_count++;
}

void sdk_focus_move(SdkNode node) {
    if (!context_node(node)) {
        return;
    }
    JuiEngine *engine = context_engine();
    engine->focus.row = engine->frame.row[node];
    engine->focus.item = engine->frame.item[node];
    engine->focus.caret = 0;
    engine->focus.anchor = 0;
    engine->focus.keyboard = true;
}

SdkNode sdk_parent(SdkNode node) {
    if (!context_node(node)) {
        return sdk_node_none;
    }
    uint32_t parent = context_engine()->frame.parent[node];
    return parent < context_engine()->frame.nodes ? parent : sdk_node_none;
}

uint32_t sdk_now_ms(void) {
    JuiEngine *engine = context_engine();
    uint64_t whole = engine != 0 ? engine->clock / jui_us_per_ms % ((uint64_t)UINT32_MAX + 1) : 0;
    uint32_t low = 0;
    for (uint32_t bit = 0; bit < sizeof low * jui_bits_per_byte; bit++) {
        low |= (whole >> bit & 1) != 0 ? 1u << bit : 0;
    }
    return low;
}

void sdk_wake_after(SdkNode node, uint32_t delay) {
    JuiEngine *engine = context_node(node) ? context_engine() : 0;
    if (engine == 0) {
        return;
    }
    uint64_t due = engine->clock + (uint64_t)delay * jui_us_per_ms;
    engine->wake_at = engine->wake_at == 0 || due < engine->wake_at ? due : engine->wake_at;
}

void sdk_a11y_description(SdkNode node, uint32_t slot) {
    JuiFrame *frame = context_node(node) ? &context_engine()->frame : 0;
    if (frame == 0) {
        return;
    }
    if (frame->description_count >= jui_description_cap) {
        frame->refused++;
        return;
    }
    JuiBytes text = context_text(node, slot);
    JuiDescription *description = &frame->descriptions[frame->description_count];
    description->node = node;
    description->offset = context_keep_text(text);
    description->length = frame->text_used - description->offset;
    frame->description_count++;
}

void jui_frame_scrim(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    JuiRect rect = {0, engine->viewport};
    JuiBytes none = {0, 0};
    frame->current = node;
    context_draw(jui_draw_scrim, rect, 0, none);
    frame->modal_first = frame->target_count;
}
