#include "parts.h"

#include "core/frame/motion.h"
#include "core/frame/panels.h"
#include "core/frame/refuse.h"
#include "core/frame/scroll.h"
#include "rt/conv.h"
enum {
    layer_shift = 24,
    dismiss_outside = 0,
    dismiss_evicted = 1,
    dismiss_tab = 2,
    dismiss_scrolled = 3
};

static uint32_t line_of(const JuiEngine *engine, uint32_t overlay) {
    return jui_frame_open_line(engine, engine->frame.overlays[overlay].caller);
}

static uint32_t overlay_index(const JuiEngine *engine, uint32_t line) {
    uint32_t index = 0;
    while (index < engine->frame.overlay_count && line_of(engine, index) != line) {
        index++;
    }
    return index;
}

__attribute__((noinline)) static void remove_open(JuiEngine *engine, uint32_t index) {
    for (uint32_t i = index; i + 1 < engine->open_count; i++) {
        engine->open[i] = engine->open[i + 1];
    }
    engine->open_count--;
}

static void drop_closed(JuiEngine *engine) {
    for (uint32_t i = engine->open_count; i > 0; i--) {
        if (overlay_index(engine, i - 1) == engine->frame.overlay_count) {
            remove_open(engine, i - 1);
        }
    }
}

static uint32_t oldest_passing(const JuiEngine *engine) {
    uint32_t oldest = jui_overlay_cap;
    for (uint32_t i = 0; i < engine->open_count; i++) {
        bool passing = engine->open[i].layer != sdk_overlay_modal;
        if (passing && (oldest == jui_overlay_cap || engine->open[i].sequence < engine->open[oldest].sequence)) {
            oldest = i;
        }
    }
    return oldest;
}

static void evict(JuiEngine *engine) {
    uint32_t oldest = oldest_passing(engine);
    if (oldest == jui_overlay_cap) {
        jui_frame_refuse(&engine->frame, jui_limit_overlays, jui_overlay_cap, 0);
        return;
    }
    uint32_t overlay = overlay_index(engine, oldest);
    if (overlay < engine->frame.overlay_count) {
        uint32_t used = parts_event(engine, engine->frame.overlays[overlay].caller, sdk_event_dismiss, dismiss_evicted);
        (void)used;
    }
    remove_open(engine, oldest);
}

static void make_room(JuiEngine *engine) {
    if (engine->frame.overlay_wanted && engine->open_count >= jui_overlay_cap) {
        evict(engine);
        engine->overlay_evicted = true;
    }
}

static void to_top(JuiEngine *engine, uint32_t node) {
    static const JuiAnchor top = {0, 0, 0, 0};
    uint32_t child = engine->frame.first[node];
    for (uint32_t left = engine->frame.count[node] + 1; left > 0; left--) {
        jui_frame_keep_scroll(engine, node, 0, &top);
        node = child;
        child++;
    }
}

static void add_line(JuiEngine *engine, const JuiOverlay *lifted) {
    to_top(engine, lifted->node);
    if (lifted->layer != sdk_overlay_anchored) {
        sdk_set_mark(lifted->node, 0);
    }
    engine->open_sequence++;
    uint32_t component = jui_component_slot_id(&engine->tables, engine->frame.row[lifted->caller]);
    uint32_t since = jui_motion_start(conv_low_u32(engine->clock), 0, JUI_THEME_WAY_OPENS);
    JuiOpenOverlay open = {component, engine->frame.item[lifted->caller], lifted->layer, engine->open_sequence, since, 0};
    engine->open[engine->open_count] = open;
    engine->open_count++;
    if (lifted->layer == sdk_overlay_modal) {
        engine->effect.flags = 0;
        engine->frame.ways.effect.kind = jui_way_effect_none;
    }
}

void overlays_open(JuiEngine *engine) {
    drop_closed(engine);
    for (uint32_t i = 0; i < engine->frame.overlay_count; i++) {
        if (line_of(engine, i) < jui_overlay_cap) {
            continue;
        }
        if (engine->open_count >= jui_overlay_cap) {
            evict(engine);
        }
        if (engine->open_count < jui_overlay_cap) {
            add_line(engine, &engine->frame.overlays[i]);
        }
    }
    make_room(engine);
}

static uint32_t height_of(uint32_t layer) {
    switch (layer) {
    case sdk_overlay_anchored: return sdk_overlay_toast;
    case sdk_overlay_toast: return sdk_overlay_anchored;
    default: return layer;
    }
}

static uint32_t stack_key(const JuiEngine *engine, uint32_t overlay) {
    uint32_t line = line_of(engine, overlay);
    uint32_t sequence = line < jui_overlay_cap ? engine->open[line].sequence : 0;
    return height_of(engine->frame.overlays[overlay].layer) << layer_shift | (sequence & ((1u << layer_shift) - 1));
}

uint32_t overlays_order(const JuiEngine *engine, uint32_t *order) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < engine->frame.overlay_count; i++) {
        uint32_t key = stack_key(engine, i);
        uint32_t spot = count;
        while (spot > 0 && stack_key(engine, order[spot - 1]) > key) {
            order[spot] = order[spot - 1];
            spot--;
        }
        order[spot] = i;
        count++;
    }
    return count;
}

static uint32_t way_share(JuiEngine *engine, uint32_t overlay) {
    uint32_t line = line_of(engine, overlay);
    if (line == jui_overlay_cap || engine->open[line].rested != 0) {
        return jui_motion_full;
    }
    JuiOpenOverlay *open = &engine->open[line];
    uint32_t kind = open->layer == sdk_overlay_modal ? JUI_THEME_WAY_COVERS : JUI_THEME_WAY_OPENS;
    uint32_t share = jui_motion_share(open->since, conv_low_u32(engine->clock), kind);
    open->rested = share == jui_motion_full;
    return share;
}

void overlays_enter(JuiEngine *engine, const uint32_t *order, uint32_t count) {
    const JuiOverlay *lifted = &engine->frame.overlays[order[0]];
    uint32_t share = way_share(engine, order[0]);
    if (lifted->layer == sdk_overlay_modal && !jui_frame_hidden(&engine->frame, lifted->node)) {
        uint32_t above = 1;
        while (above < count && engine->frame.overlays[order[above]].layer != sdk_overlay_modal) {
            above++;
        }
        jui_frame_scrim(engine, lifted->node, above < count ? way_share(engine, order[above]) : jui_motion_full - share);
    }
    jui_motion_way(engine, lifted->node, share);
}

static uint32_t top_of(const JuiEngine *engine, uint32_t least, uint32_t most) {
    uint32_t order[jui_overlay_cap];
    for (uint32_t i = overlays_order(engine, order); i > 0; i--) {
        uint32_t layer = engine->frame.overlays[order[i - 1]].layer;
        if (layer >= least && layer <= most) {
            return order[i - 1];
        }
    }
    return jui_overlay_cap;
}

uint32_t overlays_top_caller(const JuiEngine *engine) {
    uint32_t top = top_of(engine, sdk_overlay_modal, sdk_overlay_anchored);
    return top < jui_overlay_cap ? engine->frame.overlays[top].caller : jui_row_none;
}

uint32_t overlays_top_modal(const JuiEngine *engine) {
    return top_of(engine, sdk_overlay_modal, sdk_overlay_modal);
}

__attribute__((minsize)) bool overlays_dismiss_outside(JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    bool eaten = false, closed = false;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *lifted = &frame->overlays[i];
        bool outside = node == jui_row_none || !jui_frame_within(frame, node, lifted->caller);
        if (lifted->layer == sdk_overlay_anchored && outside) {
            bool faced = jui_frame_faced(frame, lifted->node);
            bool used = parts_event(engine, lifted->caller, sdk_event_dismiss, dismiss_outside) != 0;
            closed |= used;
            eaten |= used && faced;
        }
    }
    uint32_t modal = !closed && node == jui_row_none ? overlays_top_modal(engine) : jui_overlay_cap;
    if (modal < jui_overlay_cap) {
        uint32_t used = parts_event(engine, frame->overlays[modal].caller, sdk_event_dismiss, dismiss_outside);
        (void)used;
    }
    return eaten;
}

void overlays_dismiss_tab(JuiEngine *engine, uint32_t mark) {
    const JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *lifted = &frame->overlays[i];
        bool own = jui_frame_owner(frame, mark) == i || jui_frame_within(frame, lifted->node, mark);
        if (lifted->layer == sdk_overlay_anchored && own) {
            uint32_t used = parts_event(engine, lifted->caller, sdk_event_dismiss, dismiss_tab);
            (void)used;
        }
    }
}

__attribute__((minsize)) bool overlays_dismiss_unseen(JuiEngine *engine, uint32_t overlay) {
    JuiFrame *frame = &engine->frame;
    JuiOverlay *lifted = &frame->overlays[overlay];
    uint32_t caller = lifted->caller;
    bool unseen = lifted->layer == sdk_overlay_anchored && !jui_frame_faced(frame, lifted->node) &&
                  jui_frame_unseen(frame, caller, (JuiRect){frame->point[caller], frame->size[caller]});
    if (!unseen || parts_event(engine, caller, sdk_event_dismiss, dismiss_scrolled) == 0) {
        return false;
    }
    lifted->boxed = 0;
    lifted->placed = 0;
    lifted->first_target = frame->target_count;
    jui_frame_hide(frame, lifted->node);
    engine->overlay_evicted = true;
    return true;
}

uint32_t parts_bubble(JuiEngine *engine, uint32_t node, uint32_t kind, uint32_t argument) {
    for (uint32_t depth = 0; node < engine->frame.nodes && depth < jui_frame_level_cap; depth++) {
        if (parts_event(engine, node, kind, argument) != 0) {
            return 1;
        }
        node = engine->frame.parent[node];
    }
    return 0;
}

void overlays_reset(JuiEngine *engine) {
    engine->open_count = 0;
    engine->open_sequence = 0;
    engine->overlay_evicted = false;
    engine->scope_count = 0;
    engine->press.armed = false;
    engine->wake_at = 0;
    engine->call_package = 0;
    engine->activating = false;
    engine->key_repeated = false;
}
