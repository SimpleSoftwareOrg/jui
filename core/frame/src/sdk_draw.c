#include "context.h"

#include "core/host/host.h"

enum {
    byte_bits = 8,
    byte_mask = 255,
    word_bits = 32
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
    JuiBytes none = {0, 0};
    JuiEngine *engine = context_engine();
    if (engine == 0) {
        return;
    }
    uint32_t kind = box & ((1u << sdk_variant_shift) - 1);
    uint32_t count = engine->frame.draw_count;
    bool dimmed = jui_frame_disabled(&engine->frame, engine->frame.current);
    bool failed = kind == sdk_box_field && jui_frame_hinted_invalid(&engine->frame, engine->frame.current);
    uint32_t variants = (dimmed ? (uint32_t)sdk_variant_disabled : 0) | (failed ? (uint32_t)sdk_variant_error : 0);
    context_draw(jui_draw_rect, rect, box | variants << sdk_variant_shift, none);
    engine->frame.caret_rect = kind == sdk_box_caret ? rect : engine->frame.caret_rect;
    if (kind == sdk_box_selection && engine->frame.draw_count > count) {
        under_text(&engine->frame);
    }
}

void sdk_image(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size) {
    JuiRect rect = {point, size};
    if (context_node(node)) {
        context_draw(jui_draw_image, rect, 0, context_text(node, slot));
    }
}

void sdk_icon(SdkPoint point, SdkSize size, uint32_t icon, uint32_t style) {
    JuiRect rect = {point, size};
    JuiBytes none = {0, 0};
    if (context_engine() != 0) {
        context_draw(jui_draw_icon, rect, icon << sdk_pack_shift | (style & sdk_pack_mask), none);
    }
}

uint32_t sdk_token(uint32_t token) {
    return jui_host_token(token);
}

void sdk_focus(SdkNode node, SdkPoint point, SdkSize size) {
    if (!context_node(node) || jui_frame_disabled(&context_engine()->frame, node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->target_count >= jui_target_cap) {
        frame->refused++;
        return;
    }
    JuiTarget *target = &frame->targets[frame->target_count];
    target->node = node;
    target->row = frame->row[node];
    target->item = frame->item[node];
    target->rect.point = point;
    target->rect.size = size;
    frame->target_count++;
}

void sdk_drag_area(SdkNode node, SdkPoint point, SdkSize size) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiDragAreas *areas = &frame->drag_areas;
    if (areas->count >= jui_drag_area_cap) {
        frame->refused++;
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

uint32_t sdk_hovered(SdkNode node) {
    return marked(node, context_engine()->focus.hover_row, context_engine()->focus.hover_item);
}

SdkPoint sdk_hover_point(SdkNode node) {
    return sdk_hovered(node) != 0 ? context_engine()->focus.hover_at : sdk_hover_none;
}

void sdk_hover_takes(SdkNode node, uint32_t press) {
    if (sdk_hovered(node) == 0) {
        return;
    }
    JuiMarks *marks = &context_engine()->frame.marks;
    marks->pointed_node = node;
    uint32_t pressed = press != 0 ? jui_pointed_press : jui_pointed_nothing;
    marks->pointed_cursor = press == sdk_hover_text ? jui_pointed_text : pressed;
}

uint32_t sdk_pressed(SdkNode node) {
    const JuiEngine *engine = context_engine();
    uint32_t held = engine != 0 && engine->press_shown.held ? marked(node, engine->press_shown.row, engine->press_shown.item) : 0;
    return marked(node, engine->focus.pressed_row, engine->focus.item) | held;
}

uint32_t sdk_focus_visible(SdkNode node) {
    return context_node(node) && context_engine()->focus.keyboard ? sdk_focused(node) : 0;
}

uint32_t sdk_focused(SdkNode node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiEngine *engine = context_engine();
    return engine->focus.row == engine->frame.row[node] && engine->focus.item == engine->frame.item[node] ? 1 : 0;
}

uint32_t sdk_composing(SdkNode node) {
    const JuiEngine *engine = context_engine();
    return sdk_focused(node) != 0 && engine->focus.compose_end > engine->focus.compose_start ? 1 : 0;
}

static void a11y_name(JuiFrame *frame, JuiA11y *entry, JuiBytes wanted) {
    entry->text_offset = context_share_text(wanted);
    entry->text_length = frame->text_used - entry->text_offset;
    entry->flags |= entry->text_length < wanted.length ? sdk_a11y_shortened : 0;
}

void sdk_a11y(SdkNode node, uint32_t role, uint32_t slot) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->a11y_count >= jui_a11y_cap) {
        frame->refused++;
        return;
    }
    JuiBytes name = slot != sdk_slot_count ? context_text(node, slot) : (JuiBytes){0, 0};
    JuiA11y *entry = &frame->a11y[frame->a11y_count];
    entry->node = node;
    entry->role = role;
    entry->flags = (jui_frame_disabled(frame, node) ? sdk_a11y_disabled : 0) | context_child_flags(node);
    entry->flags |= context_shortened(node) ? sdk_a11y_shortened : 0;
    a11y_name(frame, entry, name.length > 0 ? name : context_name_from(node));
    entry->value_offset = frame->text_used;
    entry->value_length = 0;
    frame->a11y_count++;
}

static JuiA11y *a11y_of(JuiFrame *frame, SdkNode node) {
    for (uint32_t i = frame->a11y_count; i > 0; i--) {
        if (frame->a11y[i - 1].node == node) {
            return &frame->a11y[i - 1];
        }
    }
    return 0;
}

void sdk_a11y_state(SdkNode node, uint32_t flags, uint32_t value_slot) {
    JuiA11y *entry = context_node(node) ? a11y_of(&context_engine()->frame, node) : 0;
    if (entry == 0) {
        return;
    }
    entry->flags |= flags;
    if (value_slot != sdk_slot_count) {
        JuiFrame *frame = &context_engine()->frame;
        JuiBytes value = context_text(node, value_slot);
        entry->value_offset = context_keep_text(value);
        entry->value_length = frame->text_used - entry->value_offset;
        entry->flags |= entry->value_length < value.length ? sdk_a11y_shortened : 0;
    }
}

static uint64_t mix(uint64_t hash, uint32_t word) {
    for (uint32_t shift = 0; shift < word_bits; shift += byte_bits) {
        hash = (hash ^ (word >> shift & byte_mask)) * digest_prime;
    }
    return hash;
}

static bool shaped(uint32_t kind) {
    return kind >= jui_draw_stroke && kind <= jui_draw_arc;
}

static uint64_t mix_draw(uint64_t hash, const JuiDraw *draw) {
    hash = mix(hash, draw->kind);
    hash = mix(hash, draw->point);
    hash = mix(hash, draw->size);
    hash = mix(hash, draw->style);
    hash = mix(hash, draw->text_length);
    hash = shaped(draw->kind) ? mix(hash, draw->text_offset) : hash;
    return mix(hash, draw->clip);
}

static uint64_t mix_points(uint64_t hash, const JuiFrame *frame) {
    for (uint32_t i = 0; i < frame->point_count && i < jui_point_cap; i++) {
        hash = mix(hash, frame->points[i]);
    }
    return hash;
}

static uint64_t mix_scroll(uint64_t hash, const JuiScroll *scroll) {
    hash = mix(mix(hash, scroll->rect.point), scroll->content);
    return mix(mix(mix(hash, scroll->offset), scroll->remainder), (uint32_t)scroll->over);
}

uint64_t jui_frame_digest(const JuiFrame *frame) {
    uint64_t hash = digest_basis;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        hash = mix_draw(hash, &frame->draws[i]);
    }
    for (uint32_t i = 0; i < frame->text_used; i++) {
        hash = (hash ^ frame->text[i]) * digest_prime;
    }
    for (uint32_t i = 0; i < frame->target_count; i++) {
        hash = mix(mix(hash, frame->targets[i].rect.point), frame->targets[i].rect.size);
    }
    hash = mix_points(hash, frame);
    for (uint32_t i = 0; i < frame->a11y_count; i++) {
        hash = mix(mix(mix(hash, frame->a11y[i].role), frame->a11y[i].flags), frame->a11y[i].text_length);
    }
    for (uint32_t i = 0; i < frame->scroll_count; i++) {
        hash = mix_scroll(hash, &frame->scrolls[i]);
    }
    return hash;
}
