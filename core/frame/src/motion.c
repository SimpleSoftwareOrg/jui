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

void context_move(JuiEngine *engine, const JuiDraw *old) {
    JuiFrame *frame = &engine->frame;
    JuiDraw *draw = &frame->draws[frame->draw_count - 1];
    uint32_t whole = jui_host_token(sdk_token_motion_duration);
    uint32_t now = (uint32_t)(engine->clock / tick);
    uint32_t since = old->text_offset;
    uint32_t from = old->text_length >> jui_motion_style_shift;
    bool moving = old->text_length != 0;
    if (frame->draw_count > frame->drawn || !same_box(frame, old, draw) || stands_at_once(old->style, draw->style)) {
        return;
    }
    if (old->style != draw->style) {
        since = moving && from == draw->style ? now + now - since - whole : now - picture;
        from = old->style;
        moving = true;
    }
    uint32_t share = share_of(now - since, whole);
    if (moving && share != jui_motion_full) {
        draw->text_offset = since;
        draw->text_length = from << jui_motion_style_shift | share;
        frame->moving = true;
    }
}

void jui_motion_reset(JuiFrame *frame) {
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        JuiDraw *draw = &frame->draws[i];
        draw->clip = frame->item[draw->node];
        draw->node = frame->row[draw->node];
    }
    frame->drawn = frame->draw_count;
    frame->draw_count = 0;
    frame->moving = false;
}

static bool carried(const JuiDraw *draw) {
    bool pressed = (draw->style & (uint32_t)sdk_variant_pressed << sdk_variant_shift) != 0;
    return draw->kind == jui_draw_rect && (pressed || draw->text_length != 0);
}

uint32_t jui_motion_keep(const JuiEngine *engine, JuiMotionKept kept[jui_motion_kept_cap]) {
    const JuiFrame *frame = &engine->frame;
    uint32_t count = 0;
    for (uint32_t i = 0; i < frame->draw_count && count < jui_motion_kept_cap; i++) {
        const JuiDraw *draw = &frame->draws[i];
        if (carried(draw)) {
            kept[count] = (JuiMotionKept){i, *draw};
            kept[count].draw.node = jui_component_slot_id(&engine->tables, frame->row[draw->node]);
            kept[count].draw.clip = frame->item[draw->node];
            count++;
        }
    }
    return count;
}

void jui_motion_forget(JuiFrame *frame) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        bool stays = count < jui_motion_kept_cap && carried(&frame->draws[i]);
        count += stays ? 1 : 0;
        frame->draws[i].kind = stays ? (uint32_t)jui_draw_rect : 0;
    }
}

void jui_motion_restore(JuiEngine *engine, const JuiMotionKept *kept, uint32_t count) {
    JuiFrame *frame = &engine->frame;
    memset(frame->draws, 0, sizeof frame->draws);
    for (uint32_t i = 0; i < count && i < jui_motion_kept_cap && kept[i].index < jui_draw_cap; i++) {
        JuiDraw *draw = &frame->draws[kept[i].index];
        *draw = kept[i].draw;
        frame->row[i] = jui_component_row(&engine->tables, draw->node);
        frame->item[i] = draw->clip;
        draw->node = i;
        frame->draw_count = kept[i].index + 1;
    }
}
