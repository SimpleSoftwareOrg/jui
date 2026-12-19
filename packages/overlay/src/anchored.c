#include "parts.h"

static uint32_t panel_inset(void) {
    return sdk_token(sdk_token_gap);
}

SdkSize overlay_panel_size(SdkNode node, uint32_t first) {
    uint32_t width = overlay_menu_width;
    uint32_t height = panel_inset() * overlay_halves;
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        SdkSize item = sdk_child_size(sdk_child(node, i));
        width = overlay_more(width, sdk_width(item));
        height += sdk_height(item);
    }
    return sdk_size(width, height);
}

void overlay_panel(SdkNode node, uint32_t first, SdkPoint point, uint32_t width) {
    SdkSize panel = overlay_panel_size(node, first);
    uint32_t top = sdk_top(point) + panel_inset();
    sdk_rect(point, sdk_size(overlay_more(width, sdk_width(panel)), sdk_height(panel)), sdk_box_card);
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        SdkSize item = sdk_child_size(sdk_child(node, i));
        sdk_place(sdk_child(node, i), sdk_point(sdk_left(point), top), sdk_size(overlay_more(width, sdk_width(panel)), sdk_height(item)));
        top += sdk_height(item);
    }
}

SdkSize overlay_anchor_measure(SdkNode node, SdkSize max) {
    (void)max;
    return sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
}

static uint32_t back_off(uint32_t from, uint32_t distance) {
    return from > distance ? from - distance : 0;
}

static SdkPoint beside(SdkNode node, uint32_t slot, SdkPoint point, SdkSize anchor) {
    SdkSize panel = overlay_panel_size(node, 1);
    uint32_t gap = sdk_token(sdk_token_gap);
    switch (sdk_number(node, slot)) {
    case overlay_popover_placement_above: return sdk_point(sdk_left(point), back_off(sdk_top(point), sdk_height(panel) + gap));
    case overlay_popover_placement_start: return sdk_point(back_off(sdk_left(point), sdk_width(panel) + gap), sdk_top(point));
    case overlay_popover_placement_end: return sdk_point(sdk_left(point) + sdk_width(anchor) + gap, sdk_top(point));
    default: return sdk_point(sdk_left(point), sdk_top(point) + sdk_height(anchor) + gap);
    }
}

static void anchored_paint(SdkNode node, uint32_t slot, bool open, SdkPoint point) {
    if (sdk_child_count(node) == 0) {
        return;
    }
    SdkSize anchor = sdk_child_size(sdk_child(node, 0));
    sdk_place(sdk_child(node, 0), point, anchor);
    if (!open) {
        overlay_hide_from(node, 1);
        return;
    }
    overlay_layer(node, overlay_layer_anchored);
    overlay_panel(node, 1, beside(node, slot, point, anchor), 0);
}

static uint32_t toggle(SdkNode node, uint32_t slot, uint32_t kind, uint32_t argument) {
    if (overlay_escape(kind, argument)) {
        sdk_write_flag(node, slot, 0);
        return 1;
    }
    if (!overlay_activates(node, kind, argument)) {
        return kind == sdk_event_press ? 1 : 0;
    }
    sdk_write_flag(node, slot, overlay_shown(node, slot) ? 0 : 1);
    return 1;
}

void overlay_popover_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    anchored_paint(node, overlay_popover_placement, overlay_shown(node, overlay_popover_open), point);
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

uint32_t overlay_popover_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return toggle(node, overlay_popover_open, kind, argument);
}

void overlay_menu_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    anchored_paint(node, overlay_menu_placement, overlay_shown(node, overlay_menu_open), point);
    sdk_a11y(node, sdk_role_menu, sdk_slot_count);
}

uint32_t overlay_menu_event(SdkNode node, uint32_t kind, uint32_t argument) {
    return toggle(node, overlay_menu_open, kind, argument);
}

void overlay_context_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    anchored_paint(node, overlay_menu_placement, sdk_state(node) != 0, point);
    sdk_a11y(node, sdk_role_menu, sdk_slot_count);
}

uint32_t overlay_context_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (overlay_context(kind, argument)) {
        sdk_set_state(node, 1);
        return 1;
    }
    if (overlay_escape(kind, argument) && sdk_state(node) != 0) {
        sdk_set_state(node, 0);
        return 1;
    }
    return 0;
}

static void paint_tip(SdkNode node, SdkPoint point, SdkSize anchor) {
    SdkSize text = sdk_text_size(node, overlay_tooltip_text, sdk_style_caption, overlay_menu_width);
    uint32_t inset = sdk_token(sdk_token_gap);
    SdkSize tip = sdk_size(sdk_width(text) + inset * overlay_halves, sdk_height(text) + inset * overlay_halves);
    bool above = sdk_number(node, overlay_tooltip_placement) == overlay_tooltip_placement_above;
    uint32_t top = above ? back_off(sdk_top(point), sdk_height(tip) + inset) : sdk_top(point) + sdk_height(anchor) + inset;
    SdkPoint corner = sdk_point(sdk_left(point) + overlay_centered(sdk_width(anchor), sdk_width(tip)), top);
    overlay_layer(node, overlay_layer_anchored);
    sdk_rect(corner, tip, sdk_box_card);
    sdk_text_draw(node, overlay_tooltip_text, sdk_point(sdk_left(corner) + inset, sdk_top(corner) + inset), sdk_style_caption);
}

void overlay_tooltip_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    if (sdk_child_count(node) == 0) {
        return;
    }
    SdkNode anchor = sdk_child(node, 0);
    sdk_place(anchor, point, sdk_child_size(anchor));
    if (sdk_hovered(anchor) != 0 || sdk_focus_visible(anchor) != 0) {
        paint_tip(node, point, sdk_child_size(anchor));
    }
    sdk_a11y(node, sdk_role_tooltip, overlay_tooltip_text);
}
