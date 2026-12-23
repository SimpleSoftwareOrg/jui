#include "context.h"

#include "core/frame/refuse.h"
#include "core/frame/panels.h"

static bool lifts(const JuiFrame *frame, const JuiOverlay *lifted, uint32_t node) {
    if (lifted->children == 0) {
        return lifted->node == node;
    }
    uint32_t parent = frame->parent[node];
    return parent < frame->nodes && parent == lifted->node && node >= frame->first[parent] + lifted->from;
}

uint32_t jui_frame_overlay_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        if (lifts(frame, &frame->overlays[i], node)) {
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

static bool layer_known(SdkNode node, uint32_t layer) {
    return context_node(node) && layer >= sdk_overlay_modal && layer <= sdk_overlay_toast;
}

static bool lift(JuiFrame *frame, const JuiOverlay *overlay) {
    if (frame->overlay_count >= jui_overlay_cap) {
        frame->overlay_wanted = true;
        if (overlay->children == 0) {
            jui_frame_hide(frame, overlay->node);
        }
        return false;
    }
    frame->overlays[frame->overlay_count] = *overlay;
    frame->overlay_count++;
    return true;
}

void sdk_overlay(SdkNode node, uint32_t layer) {
    if (!layer_known(node, layer)) {
        return;
    }
    JuiEngine *engine = context_engine();
    JuiFrame *frame = &engine->frame;
    JuiOverlay overlay = {.node = node, .caller = frame->current < frame->nodes ? frame->current : node, .layer = layer};
    if (jui_frame_overlay_of(frame, node) == jui_overlay_cap && lift(frame, &overlay)) {
        viewport_constraints(engine, node);
    }
}

static bool children_lifted(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        if (frame->overlays[i].children != 0 && frame->overlays[i].node == node) {
            return true;
        }
    }
    return false;
}

void sdk_overlay_children(SdkNode node, uint32_t first, uint32_t layer) {
    if (!layer_known(node, layer)) {
        return;
    }
    JuiEngine *engine = context_engine();
    JuiFrame *frame = &engine->frame;
    JuiOverlay overlay = {.node = node, .caller = node, .layer = layer, .children = 1, .from = first};
    if (first >= frame->count[node] || children_lifted(frame, node) || !lift(frame, &overlay)) {
        return;
    }
    for (uint32_t i = first; i < frame->count[node]; i++) {
        frame->max[frame->first[node] + i] = engine->viewport;
    }
}

void sdk_overlay_box(SdkNode node, SdkPoint point, SdkSize size, uint32_t box) {
    JuiFrame *frame = context_node(node) ? &context_engine()->frame : 0;
    for (uint32_t i = 0; frame != 0 && i < frame->overlay_count; i++) {
        JuiOverlay *lifted = &frame->overlays[i];
        if (lifted->caller == node) {
            JuiRect rect = {point, size};
            lifted->box = rect;
            lifted->box_style = box;
            lifted->boxed = 1;
            return;
        }
    }
}

void jui_frame_overlay_panel(JuiEngine *engine, uint32_t overlay) {
    jui_frame_overlay_fit(engine, overlay);
    JuiFrame *frame = &engine->frame;
    JuiOverlay *lifted = &frame->overlays[overlay];
    lifted->first_target = frame->target_count;
    if (lifted->boxed == 0) {
        return;
    }
    JuiBytes none = {0, 0};
    uint32_t clip = frame->clip[lifted->caller];
    frame->current = lifted->caller;
    frame->clip[lifted->caller] = 0;
    context_draw(jui_draw_rect, lifted->box, lifted->box_style, none);
    frame->clip[lifted->caller] = clip;
}

void sdk_focus_scope(SdkNode node, uint32_t trap) {
    JuiFrame *frame = context_node(node) ? &context_engine()->frame : 0;
    if (frame == 0 || frame->again[frame->current] != 0) {
        return;
    }
    if (frame->scope_mark_count >= jui_scope_cap) {
        jui_frame_refuse(frame, jui_limit_marks, jui_scope_cap, node);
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

enum {
    ms_per_day = 86400000
};

static uint32_t low_word(uint64_t value) {
    uint32_t low = 0;
    for (uint32_t bit = 0; bit < sizeof low * jui_bits_per_byte; bit++) {
        low |= (value >> bit & 1) != 0 ? 1u << bit : 0;
    }
    return low;
}

uint32_t sdk_today(void) {
    JuiEngine *engine = context_engine();
    if (engine == 0) {
        return 0;
    }
    uint64_t days = engine->wall / ms_per_day;
    return days > UINT32_MAX ? UINT32_MAX : low_word(days);
}

static uint64_t elapsed_since(const JuiEngine *engine, const JuiValue *since) {
    if (since->type != jui_type_number || since->number.scale > jui_data_scale_cap) {
        return 0;
    }
    int64_t start = since->number.mantissa;
    for (uint32_t i = 0; i < since->number.scale; i++) {
        start /= jui_number_base;
    }
    return start > 0 && (uint64_t)start <= engine->wall ? engine->wall - (uint64_t)start : 0;
}

uint32_t sdk_elapsed_ms(SdkNode node, uint32_t slot) {
    JuiEngine *engine = context_node(node) ? context_engine() : 0;
    if (engine == 0) {
        return 0;
    }
    JuiValue since = context_eval(node, slot);
    uint64_t elapsed = elapsed_since(engine, &since);
    return elapsed > UINT32_MAX ? UINT32_MAX : low_word(elapsed);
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
        jui_frame_refuse(frame, jui_limit_descriptions, jui_description_cap, node);
        context_mark_shortened(node);
        return;
    }
    JuiBytes text = context_text(node, slot);
    JuiDescription *description = &frame->descriptions[frame->description_count];
    description->node = node;
    description->offset = context_keep_text(text);
    description->length = frame->text_used - description->offset;
    if (description->length < text.length) {
        context_mark_shortened(node);
    }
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
