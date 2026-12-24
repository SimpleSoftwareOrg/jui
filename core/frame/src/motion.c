#include "context.h"

#include "core/frame/motion.h"
#include "core/host/host.h"

#include <string.h>

enum {
    thirds = 3,
    halves = 2,
    tick = 1024,
    picture = 16
};

static uint32_t share_of(uint32_t done, uint32_t whole) {
    if (done >= whole) {
        return jui_motion_full;
    }
    uint32_t part = done * jui_motion_full / whole;
    return part * part * (thirds * jui_motion_full - halves * part) / (jui_motion_full * jui_motion_full);
}

static bool same_box(const JuiFrame *frame, const JuiDraw *old, const JuiDraw *draw) {
    return old->kind == draw->kind && old->point == draw->point && old->node == frame->row[draw->node] && old->clip == frame->item[draw->node];
}

static bool stands_at_once(uint32_t before, uint32_t after) {
    uint32_t always = (uint32_t)(sdk_variant_disabled | sdk_variant_error | sdk_variant_focused) << sdk_variant_shift;
    uint32_t pressed = after & (uint32_t)sdk_variant_pressed << sdk_variant_shift;
    return ((before ^ after) & (always | pressed)) != 0;
}

static uint32_t done_of(uint32_t since, uint32_t now, uint32_t whole) {
    uint32_t done = (now - since) / tick & ~(uint32_t)(picture - 1);
    return done < whole ? done : whole;
}

uint32_t jui_motion_share(uint32_t since, uint32_t now, uint32_t whole) {
    return share_of(done_of(since, now, whole), whole);
}

uint32_t jui_motion_start(uint32_t since, uint32_t now, uint32_t whole, bool back) {
    return now - (picture + (back ? whole - done_of(since, now, whole) : 0)) * tick;
}

static void turn(JuiDraw *way, uint32_t style, uint32_t now, uint32_t whole) {
    bool back = way->text_length != 0 && way->text_length >> jui_motion_style_shift == style;
    way->text_offset = jui_motion_start(way->text_offset, now, whole, back);
    way->text_length = way->style << jui_motion_style_shift | jui_motion_full;
}

static void move(JuiEngine *engine, JuiDraw *way) {
    JuiFrame *frame = &engine->frame;
    JuiDraw *draw = &frame->draws[frame->draw_count - 1];
    uint32_t whole = jui_host_token(sdk_token_motion_duration);
    uint32_t now = engine->clock & UINT32_MAX;
    if (frame->draw_count > frame->ways.drawn || !same_box(frame, way, draw) || stands_at_once(way->style, draw->style)) {
        return;
    }
    if (way->style != draw->style && frame->ways.after_shown) {
        turn(way, draw->style, now, whole);
    }
    uint32_t share = jui_motion_share(way->text_offset, now, whole);
    if (way->text_length != 0 && share != jui_motion_full) {
        draw->text_offset = way->text_offset;
        draw->text_length = (way->text_length & ~(uint32_t)jui_motion_mask) | share;
        frame->ways.moving = true;
    }
}

void context_box(JuiEngine *engine, JuiRect rect, uint32_t box) {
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
