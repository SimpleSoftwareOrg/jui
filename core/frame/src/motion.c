#include "context.h"

#include "core/frame/motion.h"
#include "core/host/host.h"

#include <string.h>

enum { step_us = 16384 };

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

void context_box_raw(JuiEngine *engine, SdkPoint point, SdkSize size, uint32_t box) {
    JuiRect rect = {point, size};
    JuiFrame *frame = &engine->frame;
    uint32_t count = frame->draw_count;
    JuiDraw old = frame->draws[count < jui_draw_cap ? count : 0];
    context_draw(jui_draw_rect, rect, box & ~(uint32_t)sdk_rect_eases, (JuiBytes){0, 0});
    if ((box & sdk_rect_eases) != 0 && frame->draw_count > count) {
        move(engine, &old);
    }
}

void jui_motion_reset(JuiFrame *frame) {
    if (frame->draw_count == 0 && !frame->ways.shown) {
        return;
    }
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        JuiDraw *draw = &frame->draws[i];
        draw->clip = frame->item[draw->node];
        draw->node = frame->row[draw->node];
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

void jui_motion_restore(JuiEngine *engine, const JuiMotionKept *kept, uint32_t count) {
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
