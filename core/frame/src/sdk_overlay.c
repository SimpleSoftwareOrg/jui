#include "context.h"

#include "core/frame/motion.h"
#include "core/frame/refuse.h"
#include "core/frame/panels.h"
#include "core/frame/scroll.h"
#include "core/frame/window.h"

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

static bool layer_known(SdkNode node, uint32_t layer) {
    return context_node(node) && layer >= sdk_overlay_modal && layer <= sdk_overlay_toast;
}

static bool lift(JuiFrame *frame, const JuiOverlay *overlay) {
    if (frame->overlay_count >= jui_overlay_cap) {
        frame->overlay_wanted = true;
        jui_frame_hide(frame, overlay->node);
        return false;
    }
    frame->overlays[frame->overlay_count] = *overlay;
    frame->overlay_count++;
    return true;
}

__attribute__((minsize)) void sdk_overlay(SdkNode node, uint32_t layer) {
    if (!layer_known(node, layer)) {
        return;
    }
    JuiEngine *engine = context_engine();
    JuiFrame *frame = &engine->frame;
    sdk_edge(node);
    JuiOverlay overlay = {.node = node, .caller = frame->current < frame->nodes ? frame->current : node, .layer = layer};
    if (jui_frame_overlay_of(frame, node) == jui_overlay_cap && lift(frame, &overlay)) {
        viewport_constraints(engine, node);
    }
}

void sdk_overlay_children(SdkNode node, uint32_t layer) {
    if (context_node(node)) {
        sdk_overlay(jui_frame_pane_of(&context_engine()->frame, node), layer);
    }
}

void sdk_overlay_shows(SdkNode child) {
    if (context_node(child)) {
        context_engine()->frame.shows = child;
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
            if (jui_frame_is_pane(frame, lifted->node)) {
                sdk_place(lifted->node, point, size);
            }
            return;
        }
    }
}

__attribute__((minsize)) static bool caller_unseen(JuiFrame *frame, JuiOverlay *lifted) {
    uint32_t caller = lifted->caller;
    bool hidden = lifted->layer == sdk_overlay_anchored && frame->count[lifted->node] == 0 && caller < frame->nodes &&
                  jui_frame_unseen(frame, caller, (JuiRect){frame->point[caller], frame->size[caller]});
    if (hidden) {
        lifted->boxed = 0;
        lifted->placed = 0;
        jui_frame_hide(frame, lifted->node);
    }
    return hidden;
}

__attribute__((minsize)) void jui_frame_overlay_panel(JuiEngine *engine, uint32_t overlay) {
    JuiFrame *frame = &engine->frame;
    JuiOverlay *lifted = &frame->overlays[overlay];
    lifted->first_target = frame->target_count;
    if (caller_unseen(frame, lifted)) {
        return;
    }
    jui_frame_overlay_fit(engine, overlay);
    if (lifted->boxed == 0) {
        return;
    }
    frame->current = lifted->node;
    frame->clip[lifted->node] = 0;
    uint32_t drawn = frame->draw_count;
    context_draw(jui_draw_rect, lifted->box, lifted->box_style, (JuiBytes){0, 0});
    if (frame->draw_count > drawn && frame->count[lifted->node] == 0) {
        frame->draws[drawn].node = jui_row_none;
    }
}

static bool marked(const JuiFrame *frame, SdkNode node) {
    for (uint32_t i = 0; i < frame->scope_mark_count; i++) {
        if (frame->scope_marks[i].node == node) {
            return true;
        }
    }
    return false;
}

void sdk_focus_scope(SdkNode node, uint32_t trap) {
    JuiFrame *frame = context_node(node) ? &context_engine()->frame : 0;
    if (frame == 0 || marked(frame, node)) {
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
    engine->focus.keyboard = jui_focus_shown;
    engine->focus.was_shown = !jui_frame_hidden(&engine->frame, node);
}

SdkNode sdk_parent(SdkNode node) {
    if (!context_node(node)) {
        return sdk_node_none;
    }
    const JuiFrame *frame = &context_engine()->frame;
    uint32_t parent = jui_frame_host(frame, frame->parent[node]);
    return parent < frame->nodes ? parent : sdk_node_none;
}

uint32_t sdk_now_ms(void) {
    JuiEngine *engine = context_engine();
    return engine != 0 ? jui_low_half(engine->clock / jui_us_per_ms) : 0;
}

enum {
    ms_per_day = 86400000
};

uint32_t sdk_today(void) {
    JuiEngine *engine = context_engine();
    if (engine == 0) {
        return 0;
    }
    uint64_t days = engine->wall / ms_per_day;
    return jui_unsigned_of(days);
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
    JuiValue since;
    context_eval(node, slot, &since);
    uint64_t elapsed = elapsed_since(engine, &since);
    return jui_unsigned_of(elapsed);
}

void sdk_wake_after(SdkNode node, uint32_t delay) {
    JuiEngine *engine = context_node(node) ? context_engine() : 0;
    if (engine == 0) {
        return;
    }
    jui_frame_wake(engine, engine->clock + (uint64_t)delay * jui_us_per_ms);
}

void sdk_a11y_description(SdkNode node, uint32_t slot) {
    if (!context_node(node)) {
        return;
    }
    bool full = context_engine()->frame.description_count >= jui_description_cap;
    JuiBytes text = full ? (JuiBytes){0, 0} : context_text(node, slot);
    context_describe(node, text, true);
}

void jui_frame_scrim(JuiEngine *engine, uint32_t node, uint32_t missing) {
    JuiFrame *frame = &engine->frame;
    JuiRect rect = {0, engine->viewport};
    JuiBytes none = {0, 0};
    frame->current = node;
    if (missing < jui_motion_full) {
        context_draw(jui_draw_scrim, rect, missing, none);
    }
    frame->modal_first = frame->target_count;
}
