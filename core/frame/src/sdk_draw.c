#include "context.h"
#include <string.h>

#include "core/frame/panels.h"
#include "core/frame/refuse.h"
#include "core/host/host.h"

enum {
    word_bytes = 4
};

static const uint64_t digest_basis = 14695981039346656037u;
static const uint64_t digest_prime = 1099511628211u;

static bool behind_text(const JuiFrame *frame, uint32_t index) {
    return index > 0 && frame->draws[index - 1].kind == jui_draw_text && frame->draws[index - 1].node == frame->draws[index].node;
}

static void under_text(JuiFrame *frame) {
    uint32_t index = frame->draw_count - 1;
    while (behind_text(frame, index)) {
        JuiDraw moved = frame->draws[index];
        frame->draws[index] = frame->draws[index - 1];
        frame->draws[index - 1] = moved;
        index--;
    }
}

void sdk_rect(SdkPoint point, SdkSize size, uint32_t box) {
    JuiRect rect = {point, size};
    JuiEngine *engine = context_engine();
    if (engine == 0) {
        return;
    }
    uint32_t kind = box & ((1u << sdk_variant_shift) - 1);
    uint32_t count = engine->frame.draw_count;
    bool dimmed = jui_frame_disabled(&engine->frame, engine->frame.current);
    bool failed = kind == sdk_box_field && jui_frame_hinted_invalid(&engine->frame, engine->frame.current);
    uint32_t variants = (dimmed ? (uint32_t)sdk_variant_disabled : 0) | (failed ? (uint32_t)sdk_variant_error : 0);
    context_box(engine, rect, box | variants << sdk_variant_shift);
    bool caret = kind == sdk_box_caret && engine->frame.current == engine->frame.editor_node;
    engine->frame.caret_rect = caret ? rect : engine->frame.caret_rect;
    if (kind == sdk_box_selection && engine->frame.draw_count > count) {
        under_text(&engine->frame);
    }
}

void sdk_image(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size) {
    JuiRect rect = {point, size};
    if (context_node(node)) {
        context_draw(jui_draw_image, rect, slot >> sdk_fit_shift, context_text(node, slot & ((1u << sdk_fit_shift) - 1)));
    }
}

void sdk_icon(SdkPoint point, SdkSize size, uint32_t icon, uint32_t style) {
    JuiRect rect = {point, size};
    JuiBytes none = {0, 0};
    const JuiEngine *engine = context_engine();
    if (engine != 0) {
        uint32_t ink = jui_frame_inked(engine, engine->frame.current, style & sdk_pack_mask);
        context_draw(jui_draw_icon, rect, icon << sdk_pack_shift | ink, none);
    }
}

uint32_t sdk_token(uint32_t token) {
    return jui_host_token(token);
}

__attribute__((minsize)) static bool tooltip_allows(JuiFrame *frame, uint32_t node, bool tip) {
    for (uint32_t i = frame->target_count; i > frame->target_floor; i--) {
        uint32_t owner = frame->targets[i - 1].node;
        if (owner == node || !jui_frame_within(frame, node, owner)) {
            continue;
        }
        if (tip) {
            return false;
        }
        const JuiA11y *entry = context_a11y_entry(frame, owner, false);
        if (entry != 0 && entry->role == sdk_role_tooltip) {
            frame->target_count--;
            memmove(&frame->targets[i - 1], &frame->targets[i], (frame->target_count - (i - 1)) * sizeof frame->targets[0]);
        }
    }
    return true;
}

__attribute__((minsize)) void sdk_focus(SdkNode node, SdkPoint point, SdkSize size) {
    JuiFrame *frame = &context_engine()->frame;
    if (!context_node(node) || jui_frame_disabled(frame, node)) {
        return;
    }
    bool tip = frame->a11y_count > 0 && frame->a11y[frame->a11y_count - 1].node == node && frame->a11y[frame->a11y_count - 1].role == sdk_role_tooltip;
    if ((tip || frame->tooltip_seen) && !tooltip_allows(frame, node, tip)) {
        return;
    }
    if (frame->target_count >= jui_target_cap) {
        jui_frame_refuse(frame, jui_limit_controls, jui_target_cap, node);
        return;
    }
    JuiTarget *target = &frame->targets[frame->target_count++];
    target->node = node;
    target->row = frame->row[node];
    target->item = frame->item[node];
    target->rect = (JuiRect){point, size};
    frame->tooltip_seen |= tip;
}

void sdk_drag_area(SdkNode node, SdkPoint point, SdkSize size) {
    if (!context_node(node) || context_engine()->call_fixed) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiDragAreas *areas = &frame->drag_areas;
    if (areas->count >= jui_drag_area_cap) {
        jui_frame_refuse(frame, jui_limit_marks, jui_drag_area_cap, node);
        return;
    }
    JuiDragArea area = {node, frame->row[node], frame->item[node], point, size};
    areas->items[areas->count] = area;
    areas->count++;
}

static uint32_t marked(SdkNode node, uint32_t row, uint32_t item) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiFrame *frame = &context_engine()->frame;
    return row == frame->row[node] && item == frame->item[node] ? 1 : 0;
}

__attribute__((minsize)) uint32_t sdk_hovered(SdkNode node) {
    const JuiEngine *engine = context_engine();
    bool hit = !engine->call_fixed && marked(node, engine->focus.hover_row, engine->focus.hover_item) != 0;
    return hit && (jui_frame_host(&engine->frame, node) != node) == engine->hover_pane ? 1 : 0;
}

__attribute__((minsize)) SdkPoint sdk_hover_point(SdkNode node) {
    return sdk_hovered(node) != 0 ? context_engine()->focus.hover_at : sdk_hover_none;
}

__attribute__((minsize)) void sdk_hover_takes(SdkNode node, uint32_t press) {
    if (sdk_hovered(node) == 0) {
        return;
    }
    const JuiFrame *frame = &context_engine()->frame;
    JuiMarks *marks = &context_engine()->frame.marks;
    marks->pointed_node = jui_frame_host(frame, node);
    uint32_t pressed = press != 0 ? jui_pointed_press : jui_pointed_nothing;
    marks->pointed_cursor = press == sdk_hover_text ? jui_pointed_text : pressed;
}

uint32_t sdk_pressed_part(void) {
    return context_engine()->press.part;
}

uint32_t sdk_pressed(SdkNode node) {
    const JuiPress *press = &context_engine()->press;
    bool looks = press->active || press->held || (press->armed && press->finger);
    return looks ? marked(node, press->place.row, press->place.item) : 0;
}

uint32_t sdk_focus_visible(SdkNode node) {
    return context_node(node) && context_engine()->focus.keyboard == jui_focus_shown ? sdk_focused(node) : 0;
}

uint32_t sdk_focused(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    return engine->focus.row == engine->frame.row[node] && engine->focus.item == engine->frame.item[node] ? 1 : 0;
}

__attribute__((minsize)) uint32_t sdk_composing(SdkNode node) {
    const JuiEngine *engine = context_engine();
    return sdk_focused(node) != 0 && engine->focus.compose_end > engine->focus.compose_start ? 1 : 0;
}

static uint32_t a11y_name(JuiA11y *entry, uint32_t slot) {
    uint32_t cut = context_keep_name(entry->node, slot, &entry->text_offset, &entry->text_length);
    bool none = entry->text_length == 0 && cut == 0;
    return none ? context_share_name(context_name_from(entry->node), &entry->text_offset, &entry->text_length) : cut;
}

void sdk_a11y(SdkNode node, uint32_t role, uint32_t slot) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->a11y_count >= jui_a11y_cap) {
        jui_frame_refuse(frame, jui_limit_elements, jui_a11y_cap, node);
        return;
    }
    JuiA11y *entry = &frame->a11y[frame->a11y_count];
    entry->node = node;
    entry->role = role;
    entry->flags = (jui_frame_disabled(frame, node) ? sdk_a11y_disabled : 0) | (context_engine()->call_fixed ? sdk_a11y_read_only : 0);
    entry->flags |= context_child_flags(node);
    entry->flags |= context_shortened(node) ? sdk_a11y_shortened : 0;
    entry->flags |= a11y_name(entry, slot);
    entry->value_offset = frame->text_used;
    entry->value_length = 0;
    frame->a11y_count++;
}

const JuiA11y *context_a11y(uint32_t node) {
    return context_a11y_entry(&context_engine()->frame, node, false);
}

void sdk_a11y_state(SdkNode node, uint32_t flags, uint32_t value_slot) {
    JuiA11y *entry = context_node(node) ? context_a11y_entry(&context_engine()->frame, node, false) : 0;
    if (entry == 0) {
        return;
    }
    entry->flags |= flags;
    if (value_slot != sdk_slot_count) {
        JuiBytes value = context_text(node, value_slot);
        context_place_text(value, &entry->value_offset, &entry->value_length);
        entry->flags |= entry->value_length < value.length ? sdk_a11y_shortened : 0;
    }
    if ((flags & (sdk_a11y_invalid | sdk_a11y_disabled)) != 0 && sdk_check_notes(node) > 0) {
        sdk_scratch_clear();
        (void)sdk_check_note(node, 0);
        sdk_a11y_hint(node, 0, node, sdk_ref_scratch);
    }
}

static uint64_t mix(uint64_t hash, const uint32_t *words, uint32_t count) {
    const void *bytes = words;
    return jui_bytes_mix(hash, (JuiBytes){bytes, count * word_bytes});
}

static bool shaped(uint32_t kind) {
    return kind >= jui_draw_stroke && kind <= jui_draw_arc;
}

static uint64_t mix_draw(uint64_t hash, const JuiDraw *draw, uint32_t order) {
    const uint32_t words[] = {draw->kind, draw->point, draw->size, draw->style, draw->text_length, order};
    hash = mix(hash, words, sizeof words / sizeof words[0]);
    hash = shaped(draw->kind) ? mix(hash, &draw->text_offset, 1) : hash;
    return mix(hash, &draw->clip, 1);
}

static uint64_t mix_a11y(uint64_t hash, const JuiA11y *entry) {
    const uint32_t words[] = {entry->role, entry->flags, entry->text_length};
    return mix(hash, words, sizeof words / sizeof words[0]);
}

static uint64_t mix_scroll(uint64_t hash, const JuiScroll *scroll) {
    const uint32_t words[] = {scroll->rect.point, scroll->content, scroll->offset, scroll->remainder, (uint32_t)scroll->over};
    return mix(hash, words, sizeof words / sizeof words[0]);
}

static uint64_t mix_draws(uint64_t hash, const JuiFrame *frame) {
    uint32_t order = 0;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        order += i > 0 && frame->draws[i].node != frame->draws[i - 1].node ? 1 : 0;
        hash = mix_draw(hash, &frame->draws[i], order);
    }
    return hash;
}

static uint64_t mix_effect(uint64_t hash, const JuiWayEffect *effect) {
    if (effect->kind == jui_way_effect_none) {
        return hash;
    }
    const uint32_t words[] = {effect->draw, effect->point, effect->kind, effect->progress, effect->alpha};
    return mix(hash, words, sizeof words / sizeof words[0]);
}

uint64_t jui_frame_digest(const JuiFrame *frame) {
    uint64_t hash = mix_effect(mix_draws(digest_basis, frame), &frame->ways.effect);
    hash = (hash ^ frame->unread) * digest_prime;
    hash = jui_bytes_mix(hash, (JuiBytes){frame->text, frame->text_used});
    for (uint32_t i = 0; i < frame->target_count; i++) {
        const uint32_t words[] = {frame->targets[i].rect.point, frame->targets[i].rect.size};
        hash = mix(hash, words, sizeof words / sizeof words[0]);
    }
    hash = mix(hash, frame->points, context_min(frame->point_count, jui_point_cap));
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        hash = mix_a11y(hash, &frame->a11y[i]);
    }
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        hash = mix_scroll(hash, &frame->scrolls[i]);
    }
    return hash;
}
