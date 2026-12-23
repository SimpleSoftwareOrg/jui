#include <string.h>

#include "core/frame/names.h"
#include "pass.h"

enum {
    wake_millisecond_us = 1000,
    wake_horizon_ticks = 60
};

typedef struct {
    uint32_t node;
    bool changed;
} DrawChange;

static _Alignas(8) JuiEngine shadow_engine;
static uint64_t name_hashes[jui_a11y_cap];

static void shadow_copy(const JuiEngine *engine) {
    memcpy(&shadow_engine, engine, sizeof shadow_engine);
    shadow_engine.tables.arena.storage.bytes = shadow_engine.tables.bytes;
    shadow_engine.tables.arena.storage.offsets = shadow_engine.tables.offsets;
    shadow_engine.data.arena.storage.bytes = shadow_engine.data.bytes;
    shadow_engine.data.arena.storage.offsets = shadow_engine.data.offsets;
    shadow_engine.writer.buffer = shadow_engine.outbox;
    shadow_engine.call_package = 0;
    shadow_engine.expr.called.length = 0;
    shadow_engine.expr.stack_used = 0;
    shadow_engine.expr.member_used = 0;
    shadow_engine.expr.scratch_used = 0;
}

static bool shadow_tick(uint64_t wake) {
    _Alignas(8) RecordsFrame tick;
    memset(&tick, 0, sizeof tick);
    tick.header.length = sizeof tick;
    tick.header.kind = records_kind_frame;
    tick.time = wake;
    tick.wall = shadow_engine.wall + (wake - shadow_engine.clock) / wake_millisecond_us;
    JuiBytes bytes = {(const uint8_t *)&tick, sizeof tick};
    bool applied = jui_engine_apply(&shadow_engine, bytes) == jui_apply_ok;
    if (applied) {
        jui_engine_frame(&shadow_engine);
    }
    return applied;
}

static bool bytes_equal(JuiBytes left, JuiBytes right) {
    return left.length == right.length && (left.length == 0 || memcmp(left.bytes, right.bytes, left.length) == 0);
}

static JuiBytes slice_of(const JuiFrame *frame, uint32_t offset, uint32_t length) {
    JuiBytes bytes = {frame->text + offset, length};
    return bytes;
}

static uint64_t shadow_name_hash(const JuiA11y *entry) {
    JuiBytes name = jui_frame_name(&shadow_engine, entry->node, entry->text_offset, entry->text_length);
    uint64_t hash = 1469598103934665603ull;
    for (uint32_t index = 0; index < name.length; index++) {
        hash = (hash ^ name.bytes[index]) * 1099511628211ull;
    }
    return hash;
}

static void copy_with_names(const JuiEngine *engine) {
    shadow_copy(engine);
    for (uint32_t index = 0; index < shadow_engine.frame.a11y_count; index++) {
        name_hashes[index] = shadow_name_hash(&shadow_engine.frame.a11y[index]);
    }
    shadow_copy(engine);
}

static bool same_draw_head(const JuiDraw *left, const JuiDraw *right) {
    return left->kind == right->kind && left->node == right->node && left->style == right->style && left->clip == right->clip;
}

static bool places_match(const JuiFrame *before, const DrawChange *change) {
    const JuiFrame *after = &shadow_engine.frame;
    for (uint32_t index = 0; index < before->draw_count; index++) {
        const JuiDraw *left = &before->draws[index];
        const JuiDraw *right = &after->draws[index];
        bool same = memcmp(&left->point, &right->point, sizeof left->point) == 0 &&
                    memcmp(&left->size, &right->size, sizeof left->size) == 0;
        if (!same && left->node != change->node) {
            return false;
        }
    }
    return true;
}

static bool draws_match(const JuiEngine *engine, const JuiFrame *before, DrawChange *change) {
    const JuiFrame *after = &shadow_engine.frame;
    if (before->draw_count != after->draw_count) {
        return false;
    }
    for (uint32_t index = 0; index < before->draw_count; index++) {
        const JuiDraw *left = &before->draws[index];
        const JuiDraw *right = &after->draws[index];
        JuiBytes left_text = jui_engine_draw_text(engine, left);
        JuiBytes right_text = jui_engine_draw_text(&shadow_engine, right);
        if (!same_draw_head(left, right) || (!bytes_equal(left_text, right_text) && left->kind != jui_draw_text)) {
            return false;
        }
        if (!bytes_equal(left_text, right_text)) {
            if (change->changed && change->node != left->node) {
                return false;
            }
            change->changed = true;
            change->node = left->node;
        }
    }
    return true;
}

static bool a11y_value_ok(const JuiA11y *entry, const DrawChange *change, bool same) {
    return same || (change->changed && change->node == entry->node);
}

static bool a11y_match(const JuiFrame *before, const JuiFrame *after, const DrawChange *change) {
    if (before->a11y_count != after->a11y_count) {
        return false;
    }
    for (uint32_t index = 0; index < before->a11y_count; index++) {
        const JuiA11y *left = &before->a11y[index];
        const JuiA11y *right = &after->a11y[index];
        bool same_shape = left->node == right->node && left->role == right->role && left->flags == right->flags;
        bool same_text = name_hashes[index] == shadow_name_hash(right);
        bool same_value = bytes_equal(slice_of(before, left->value_offset, left->value_length),
                                      slice_of(after, right->value_offset, right->value_length));
        if (!same_shape || !same_text || !a11y_value_ok(left, change, same_value)) {
            return false;
        }
    }
    return true;
}

static bool descriptions_match(const JuiFrame *before, const JuiFrame *after) {
    if (before->description_count != after->description_count) {
        return false;
    }
    for (uint32_t index = 0; index < before->description_count; index++) {
        const JuiDescription *left = &before->descriptions[index];
        const JuiDescription *right = &after->descriptions[index];
        bool same = left->node == right->node && bytes_equal(slice_of(before, left->offset, left->length),
                                                             slice_of(after, right->offset, right->length));
        if (!same) {
            return false;
        }
    }
    return true;
}

static bool layout_match(const JuiFrame *before, const JuiFrame *after) {
    if (before->refused != after->refused || before->target_count != after->target_count ||
        before->overlay_count != after->overlay_count) {
        return false;
    }
    for (uint32_t index = 0; index < before->overlay_count; index++) {
        if (before->overlays[index].node != after->overlays[index].node ||
            before->overlays[index].layer != after->overlays[index].layer) {
            return false;
        }
    }
    for (uint32_t index = 0; index < before->target_count; index++) {
        if (before->targets[index].node != after->targets[index].node) {
            return false;
        }
    }
    return true;
}

static bool same_outbox(const JuiEngine *engine, const JuiEngine *shadow) {
    JuiBytes left = jui_engine_outbox(engine);
    JuiBytes right = jui_engine_outbox(shadow);
    return bytes_equal(left, right);
}

static bool shadow_matches(const JuiEngine *engine, uint64_t data) {
    const JuiFrame *before = &engine->frame;
    const JuiFrame *after = &shadow_engine.frame;
    DrawChange change = {jui_row_none, false};
    if (timeline_data_hash(&shadow_engine.data) != data || !same_outbox(engine, &shadow_engine)) {
        return false;
    }
    if (!layout_match(before, after) || !draws_match(engine, before, &change) || !change.changed) {
        return false;
    }
    return places_match(before, &change) && a11y_match(before, after, &change) && descriptions_match(before, after);
}

static bool wake_can_animate(const JuiEngine *engine) {
    return engine->wake_at > engine->clock && !engine->drag.gliding && !engine->drag.springing &&
           !engine->long_press.armed && !jui_scroll_bar_fading(engine);
}

bool timeline_wake_only_clock(JuiEngine *engine, uint64_t data) {
    if (!wake_can_animate(engine)) {
        return false;
    }
    copy_with_names(engine);
    bool only = true;
    for (uint32_t ticks = 0; only && ticks < wake_horizon_ticks && wake_can_animate(&shadow_engine); ticks++) {
        only = shadow_tick(shadow_engine.wake_at) && shadow_matches(engine, data);
    }
    jui_frame_enter(engine);
    return only;
}
