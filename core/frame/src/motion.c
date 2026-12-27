#include "context.h"

#include "core/frame/motion.h"
#include "core/frame/window.h"
#include "core/host/host.h"
#include "core/scroll/scroll.h"
#include "theme/theme_axes.h"

#include <string.h>

enum {
    step_us = 16384,
    wave_spread_us = 400000,
    wave_fade_us = 2000000,
    wave_calm_us = 65536,
    wave_min_alpha = 2,
    ripple_us = 250000,
    circ_unit = 1024
};

static bool same_box(const JuiFrame *frame, const JuiDraw *old, const JuiDraw *draw) {
    return old->kind == draw->kind && old->point == draw->point && old->node == frame->row[draw->node] && old->clip == frame->item[draw->node];
}

static bool stands_at_once(uint32_t before, uint32_t after) {
    uint32_t always = (uint32_t)(sdk_variant_disabled | sdk_variant_error | sdk_variant_focused) << sdk_variant_shift;
    uint32_t pressed = after & (uint32_t)sdk_variant_pressed << sdk_variant_shift;
    return ((before ^ after) & (always | pressed)) != 0;
}

uint32_t jui_frame_open_line(const JuiEngine *engine, uint32_t caller) {
    uint32_t component = jui_component_slot_id(&engine->tables, engine->frame.row[caller]);
    for (uint32_t i = 0; i < engine->open_count; i++) {
        if (engine->open[i].component == component && engine->open[i].item == engine->frame.item[caller]) {
            return i;
        }
    }
    return jui_overlay_cap;
}

uint32_t jui_motion_share(uint32_t since, uint32_t now, uint32_t kind) {
    return jui_host_way(kind, (now - since) / step_us);
}

uint32_t jui_motion_start(uint32_t now, uint32_t share, uint32_t kind) {
    uint32_t step = 1;
    while (jui_host_way(kind, step) < share) {
        step++;
    }
    return now - step * step_us;
}

void jui_motion_way(JuiEngine *engine, uint32_t node, uint32_t share) {
    JuiFrame *frame = &engine->frame;
    frame->current = node;
    context_draw(jui_draw_way, (JuiRect){0, 0}, share, (JuiBytes){0, 0});
    frame->ways.moving = frame->ways.moving || share != jui_motion_full;
}

static void turn(JuiDraw *way, uint32_t style, uint32_t now) {
    bool back = way->text_length != 0 && way->text_length >> jui_motion_style_shift == style;
    way->text_offset = jui_motion_start(now, back ? jui_motion_full - jui_motion_share(way->text_offset, now, JUI_THEME_WAY_COLOUR) : 0, JUI_THEME_WAY_COLOUR);
    way->text_length = way->style << jui_motion_style_shift | jui_motion_full;
}

static void move(JuiEngine *engine, JuiDraw *way) {
    JuiFrame *frame = &engine->frame;
    JuiDraw *draw = &frame->draws[frame->draw_count - 1];
    uint32_t now = engine->clock & UINT32_MAX;
    if (frame->draw_count > frame->ways.drawn || !same_box(frame, way, draw) || stands_at_once(way->style, draw->style)) {
        return;
    }
    if (way->style != draw->style && frame->ways.after_shown) {
        turn(way, draw->style, now);
    }
    uint32_t share = jui_motion_share(way->text_offset, now, JUI_THEME_WAY_COLOUR);
    if (way->text_length != 0 && share != jui_motion_full) {
        draw->text_offset = way->text_offset;
        draw->text_length = (way->text_length & ~(uint32_t)jui_motion_mask) | share;
        frame->ways.moving = true;
    }
}

static uint32_t ease_out_circ(uint32_t elapsed, uint32_t duration) {
    if (elapsed >= duration) {
        return jui_motion_full;
    }
    uint32_t left = circ_unit - elapsed * circ_unit / duration;
    uint32_t root = jui_square_root((uint64_t)(circ_unit * circ_unit - left * left)) & UINT32_MAX;
    return root * jui_motion_full / circ_unit;
}

static uint32_t ease_out(uint32_t elapsed, uint32_t duration) {
    if (elapsed >= duration) {
        return jui_motion_full;
    }
    uint32_t left = jui_motion_full - elapsed * jui_motion_full / duration;
    return jui_motion_full - left * left / jui_motion_full;
}

void jui_effect_start(JuiEngine *engine, JuiPlace place, uint32_t point, bool held) {
    uint32_t now = engine->clock & UINT32_MAX;
    bool moves = jui_host_token(sdk_token_motion_duration) != 0;
    uint8_t flags = (moves ? jui_effect_live | (held ? jui_effect_held : jui_effect_counted) : 0) & UINT8_MAX;
    engine->effect = (JuiPressEffect){place, point, now, held ? 0 : now, flags};
}

void jui_effect_end(JuiEngine *engine, bool counted) {
    JuiPressEffect *effect = &engine->effect;
    if ((effect->flags & jui_effect_held) != 0) {
        effect->lifted = engine->clock & UINT32_MAX;
        effect->flags = (jui_effect_live | (counted ? jui_effect_counted : 0)) & UINT8_MAX;
    }
}

static bool effect_matches(const JuiEngine *engine, const JuiDraw *draw, uint32_t box) {
    const JuiPressEffect *effect = &engine->effect;
    bool field = (box & ((1u << sdk_variant_shift) - 1)) == sdk_box_field;
    bool off = field || (box & (uint32_t)sdk_variant_disabled << sdk_variant_shift) != 0;
    bool live = (effect->flags & jui_effect_live) != 0 && jui_host_token(sdk_token_motion_duration) != 0;
    return live && !off && effect->place.row == engine->frame.row[draw->node] && effect->place.item == engine->frame.item[draw->node];
}

static void wave_goes_on(JuiEngine *engine, uint32_t age, uint32_t past) {
    if (age < wave_spread_us) {
        engine->frame.ways.moving = true;
    } else {
        jui_frame_wake(engine, engine->clock + wave_calm_us - past);
    }
}

static void effect_wave(JuiEngine *engine, uint32_t index, uint32_t now) {
    JuiPressEffect *effect = &engine->effect;
    if ((effect->flags & jui_effect_held) != 0) {
        engine->frame.ways.effect.draw = index;
        return;
    }
    uint32_t age = now - effect->lifted;
    uint32_t past = age < wave_spread_us ? age % step_us : (age - wave_spread_us) % wave_calm_us;
    uint32_t alpha = jui_motion_full - ease_out_circ(age - past, wave_fade_us);
    if ((effect->flags & jui_effect_counted) == 0 || age >= wave_fade_us || jui_wave_alpha * alpha < wave_min_alpha * jui_motion_full) {
        effect->flags = 0;
        return;
    }
    uint32_t spread = ease_out_circ(age - past, wave_spread_us);
    engine->frame.ways.effect = (JuiWayEffect){index, effect->point, spread, alpha, spread > 0 ? jui_way_effect_wave : jui_way_effect_none};
    wave_goes_on(engine, age, past);
}

static void effect_ripple(JuiEngine *engine, uint32_t index, uint32_t now) {
    JuiPressEffect *effect = &engine->effect;
    bool held = (effect->flags & jui_effect_held) != 0;
    bool counted = (effect->flags & jui_effect_counted) != 0;
    uint32_t grow_age = now - effect->down;
    uint32_t fade_start = counted && effect->lifted - effect->down < ripple_us ? effect->down + ripple_us : effect->lifted;
    uint32_t alpha = jui_motion_full;
    if (!held && (int32_t)(now - fade_start) >= 0) {
        uint32_t fade_age = now - fade_start;
        alpha = jui_motion_full - ease_out(fade_age - fade_age % step_us, ripple_us);
        if (fade_age >= ripple_us || jui_ripple_alpha * alpha < jui_motion_full) {
            effect->flags = 0;
            return;
        }
    }
    uint32_t grown = grow_age < ripple_us ? ease_out(grow_age - grow_age % step_us, ripple_us) : jui_motion_full;
    engine->frame.ways.effect = (JuiWayEffect){index, effect->point, grown, alpha, jui_way_effect_ripple};
    engine->frame.ways.moving = engine->frame.ways.moving || grow_age < ripple_us || !held;
}

static void effect_draw(JuiEngine *engine, uint32_t index, uint32_t box) {
    if (!effect_matches(engine, &engine->frame.draws[index], box)) {
        return;
    }
    uint32_t now = engine->clock & UINT32_MAX;
    if (jui_host_theme_id() == JUI_THEME_ID_MATERIAL) {
        effect_ripple(engine, index, now);
    } else {
        effect_wave(engine, index, now);
    }
}

void context_box_raw(JuiEngine *engine, SdkPoint point, SdkSize size, uint32_t box) {
    JuiRect rect = {point, size};
    JuiFrame *frame = &engine->frame;
    uint32_t count = frame->draw_count;
    JuiDraw old = frame->draws[count < jui_draw_cap ? count : 0];
    context_draw(jui_draw_rect, rect, box & ~(uint32_t)sdk_rect_eases, (JuiBytes){0, 0});
    if ((box & sdk_rect_eases) != 0 && frame->draw_count > count) {
        move(engine, &old);
        effect_draw(engine, count, box);
    }
}

void jui_motion_reset(JuiFrame *frame) {
    frame->ways.effect.kind = jui_way_effect_none;
    frame->ways.effect.draw = UINT32_MAX;
    if (frame->draw_count == 0 && !frame->ways.shown) {
        return;
    }
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        JuiDraw *draw = &frame->draws[i];
        if (draw->node < jui_frame_node_cap) {
            draw->clip = frame->item[draw->node];
            draw->node = frame->row[draw->node];
        }
    }
    frame->ways.drawn = frame->draw_count;
    frame->ways.after_shown = frame->ways.shown;
    frame->ways.shown = false;
    frame->draw_count = 0;
    frame->ways.moving = false;
}

static bool carried(const JuiDraw *draw) {
    bool pressed = (draw->style & (uint32_t)sdk_variant_pressed << sdk_variant_shift) != 0;
    return draw->kind == jui_draw_rect && (pressed || draw->text_length != 0);
}

uint32_t jui_motion_keep(JuiEngine *engine, JuiMotionKept kept[jui_motion_kept_cap]) {
    JuiFrame *frame = &engine->frame;
    uint32_t count = 0;
    frame->ways.shown = true;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        JuiDraw *draw = &frame->draws[i];
        if (count < jui_motion_kept_cap && carried(draw)) {
            kept[count] = (JuiMotionKept){i, *draw};
            kept[count].draw.node = jui_component_slot_id(&engine->tables, frame->row[draw->node]);
            kept[count].draw.clip = frame->item[draw->node];
            count++;
        } else {
            draw->kind = 0;
        }
    }
    return count;
}

__attribute__((minsize)) void jui_motion_restore(JuiEngine *engine, const JuiMotionKept *kept, uint32_t count) {
    JuiFrame *frame = &engine->frame;
    memset(frame->draws, 0, sizeof frame->draws);
    frame->ways.shown = true;
    for (uint32_t i = 0; i < count && i < jui_motion_kept_cap && kept[i].index < jui_draw_cap; i++) {
        JuiDraw *draw = &frame->draws[kept[i].index];
        *draw = kept[i].draw;
        frame->row[i] = jui_component_row(&engine->tables, draw->node);
        frame->item[i] = draw->clip;
        draw->node = i;
        frame->draw_count = kept[i].index + 1;
    }
}
