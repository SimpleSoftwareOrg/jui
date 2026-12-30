#include "parts.h"

static uint32_t panel_inset(void) {
    return sdk_token(sdk_token_gap);
}

SdkSize overlay_panel_size(SdkNode node, uint32_t first) {
    uint32_t width = overlay_menu_width;
    uint32_t height = panel_inset() * overlay_halves;
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize item = sdk_child_size(child);
        width = sdk_kind(child) == overlay_menu_item ? overlay_more(width, sdk_width(item)) : width;
        height += sdk_height(item);
    }
    return sdk_size(width, height);
}

void overlay_panel(SdkNode node, uint32_t first, SdkPoint point) {
    SdkSize panel = overlay_panel_size(node, first);
    uint32_t top = sdk_top(point) + panel_inset();
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        SdkSize item = sdk_child_size(sdk_child(node, i));
        sdk_place(sdk_child(node, i), sdk_point(sdk_left(point), top), sdk_size(sdk_width(panel), sdk_height(item)));
        top += sdk_height(item);
    }
    sdk_overlay_box(node, point, panel, sdk_box_popup);
}

SdkSize overlay_anchor_measure(SdkNode node, SdkSize max) {
    (void)max;
    SdkSize anchor = sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
    uint32_t control = sdk_token(sdk_token_control_height);
    bool touch = sdk_kind(node) != overlay_tooltip && control >= overlay_touch_target && sdk_height(anchor) < control;
    return touch ? sdk_size(sdk_width(anchor), control) : anchor;
}

static uint32_t back_off(uint32_t from, uint32_t distance) {
    return from > distance ? from - distance : 0;
}

static SdkSize panel_of(SdkNode node) {
    return sdk_kind(node) == overlay_popover ? sdk_child_size(sdk_child(node, 1)) : overlay_panel_size(node, 1);
}

_Static_assert(overlay_popover_placement == overlay_menu_placement, "Popover and Menu keep placement in one slot");

static SdkPoint beside(SdkNode node, SdkPoint point, SdkSize anchor) {
    SdkSize panel = panel_of(node);
    uint32_t gap = sdk_token(sdk_token_gap);
    switch (sdk_number(node, overlay_popover_placement)) {
    case overlay_popover_placement_above: return sdk_point(sdk_left(point), back_off(sdk_top(point), sdk_height(panel) + gap));
    case overlay_popover_placement_start: return sdk_point(back_off(sdk_left(point), sdk_width(panel) + gap), sdk_top(point));
    case overlay_popover_placement_end: return sdk_point(sdk_left(point) + sdk_width(anchor) + gap, sdk_top(point));
    default: return sdk_point(sdk_left(point), sdk_top(point) + sdk_height(anchor) + gap);
    }
}

static SdkNode opener(SdkNode node) {
    return sdk_opener(node, sdk_kind(node) == overlay_menu ? sdk_opens_menu : sdk_opens_panel);
}

static void paint_pointed(SdkNode node, SdkPoint point, SdkSize anchor) {
    SdkPoint where = sdk_hover_point(node);
    if (where != sdk_hover_none && sdk_left(where) < sdk_width(anchor) && sdk_top(where) < sdk_height(anchor)) {
        sdk_hover_takes(node, 1);
        sdk_rect(point, anchor, sdk_box_button_borderless | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    }
}

static void anchor_place(SdkNode node, SdkPoint point, SdkSize anchor) {
    SdkSize own = sdk_child_size(sdk_child(node, 0));
    uint32_t inner = sdk_height(own) < sdk_height(anchor) ? sdk_height(own) : sdk_height(anchor);
    SdkPoint top = sdk_point(sdk_left(point), sdk_top(point) + overlay_centered(sdk_height(anchor), inner));
    sdk_place(sdk_child(node, 0), top, sdk_size(sdk_width(anchor), inner));
    if (opener(node) != sdk_node_none) {
        return;
    }
    paint_pointed(node, point, anchor);
    sdk_focus(node, point, anchor);
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, anchor, sdk_box_focus_ring);
    }
}

static void announce(SdkNode node, uint32_t role, bool open) {
    sdk_a11y(node, role, sdk_slot_count);
    sdk_a11y_state(node, sdk_a11y_has_expanded | (open ? sdk_a11y_expanded : 0), sdk_slot_count);
}

static void announce_anchored(SdkNode node, bool open) {
    uint32_t role = sdk_kind(node) == overlay_popover ? sdk_role_group : sdk_role_menu;
    SdkNode button = opener(node);
    if (button == sdk_node_none) {
        announce(node, role, open);
        return;
    }
    sdk_a11y(node, role, sdk_slot_count);
    if (open) {
        sdk_a11y_child_state(button, sdk_a11y_expanded);
    }
}

static void anchored_paint(SdkNode node, bool open, SdkPoint point, SdkSize anchor) {
    if (sdk_child_count(node) == 0) {
        return;
    }
    anchor_place(node, point, anchor);
    if (!open) {
        overlay_hide_from(node, 1);
    } else if (sdk_kind(node) == overlay_popover) {
        sdk_place(sdk_child(node, 1), beside(node, point, anchor), sdk_child_size(sdk_child(node, 1)));
    } else {
        overlay_panel(node, 1, beside(node, point, anchor));
    }
    announce_anchored(node, open);
}

static bool triggers(SdkNode node, bool open, uint32_t kind, uint32_t argument) {
    bool used = overlay_activates(node, kind, argument) || (kind == sdk_event_key && argument == sdk_key_down);
    SdkNode button = opener(node);
    SdkNode anchor = button != sdk_node_none ? button : sdk_child(node, 0);
    bool here = sdk_focused(node) != 0 || sdk_focused(anchor) != 0;
    return used && (here || (!open && button != sdk_node_none));
}

static uint32_t toggle(SdkNode node, uint32_t slot, uint32_t kind, uint32_t argument) {
    bool open = overlay_shown(node, slot);
    if (open && overlay_closing(kind, argument)) {
        sdk_history_quiet(node);
        sdk_write_flag(node, slot, 0);
        return 1;
    }
    if (!triggers(node, open, kind, argument)) {
        return kind == sdk_event_press ? 1 : 0;
    }
    bool down = kind == sdk_event_key && argument == sdk_key_down;
    sdk_history_quiet(node);
    sdk_write_flag(node, slot, open && !down ? 0 : 1);
    return 1;
}

void overlay_popover_constrain(SdkNode node, SdkSize max) {
    (void)opener(node);
    if (!overlay_live(node, overlay_popover_open, max) || sdk_child_count(node) < overlay_halves) {
        overlay_hide_from(node, 1);
        return;
    }
    overlay_hide_from(node, overlay_halves);
    sdk_overlay(sdk_child(node, 1), sdk_overlay_anchored);
    sdk_focus_scope(sdk_child(node, 1), 0);
}

void overlay_popover_paint(SdkNode node, SdkPoint point, SdkSize size) {
    bool open = overlay_shown(node, overlay_popover_open) && sdk_child_count(node) >= overlay_halves;
    anchored_paint(node, open && size != 0, point, size);
}

enum {
    dismiss_scrolled = 3
};

static bool scrolled_off(uint32_t kind, uint32_t argument) {
    return kind == sdk_event_dismiss && argument == dismiss_scrolled;
}

uint32_t overlay_popover_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (scrolled_off(kind, argument)) {
        return 0;
    }
    return toggle(node, overlay_popover_open, kind, argument);
}

static void open_constrain(SdkNode node, bool open, SdkSize max) {
    if (!open || max == 0 || sdk_child_count(node) < overlay_halves) {
        overlay_hide_from(node, 1);
        return;
    }
    sdk_overlay_children(node, sdk_overlay_anchored);
    sdk_focus_scope(sdk_child(node, 1), 0);
}

void overlay_menu_constrain(SdkNode node, SdkSize max) {
    (void)opener(node);
    open_constrain(node, overlay_shown(node, overlay_menu_open), max);
}

static bool menu_stays(SdkNode node) {
    if (!overlay_shown(node, overlay_menu_open)) {
        overlay_settle(node, 0);
        return false;
    }
    bool within = overlay_focus_within(node) || sdk_focused(opener(node)) != 0;
    if (!within && sdk_state(node) != 0) {
        overlay_settle(node, 0);
        sdk_history_quiet(node);
        sdk_write_flag(node, overlay_menu_open, 0);
        return false;
    }
    overlay_settle(node, within ? 1 : sdk_state(node));
    return true;
}

void overlay_menu_paint(SdkNode node, SdkPoint point, SdkSize size) {
    anchored_paint(node, size != 0 && menu_stays(node), point, size);
}

uint32_t overlay_menu_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (scrolled_off(kind, argument) && sdk_writes(node, overlay_menu_open) == 0) {
        return 0;
    }
    return toggle(node, overlay_menu_open, kind, argument);
}

void overlay_context_constrain(SdkNode node, SdkSize max) {
    open_constrain(node, sdk_state(node) != 0, max);
}

static SdkPoint context_point(SdkNode node, SdkPoint point) {
    SdkPoint pointer = sdk_state(node);
    return sdk_point(sdk_left(point) + sdk_left(pointer), sdk_top(point) + back_off(sdk_top(pointer), 1));
}

void overlay_context_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_state(node) != 0 && !overlay_focus_within(node)) {
        sdk_set_state(node, 0);
    }
    bool open = sdk_state(node) != 0 && size != 0;
    if (sdk_child_count(node) == 0) {
        return;
    }
    sdk_place(sdk_child(node, 0), point, size);
    if (open) {
        overlay_panel(node, 1, context_point(node, point));
    } else {
        overlay_hide_from(node, 1);
    }
    announce(node, sdk_role_menu, open);
}

uint32_t overlay_context_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_context) {
        sdk_set_state(node, sdk_point(sdk_left(argument), sdk_top(argument) + 1));
        return 1;
    }
    if (overlay_closing(kind, argument) && sdk_state(node) != 0) {
        sdk_set_state(node, 0);
        return 1;
    }
    return 0;
}

static uint32_t window_width(SdkNode node) {
    SdkNode parent = sdk_parent(node);
    while (parent != sdk_node_none) {
        node = parent;
        parent = sdk_parent(node);
    }
    return sdk_width(sdk_child_size(node));
}

static SdkPoint tip_corner(SdkNode node, SdkPoint point, SdkSize anchor, SdkSize tip) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t room = window_width(node);
    uint32_t left = overlay_less(sdk_left(point) + overlay_centered(sdk_width(anchor), sdk_width(tip)), back_off(room, sdk_width(tip)));
    uint32_t middle = sdk_top(point) + overlay_centered(sdk_height(anchor), sdk_height(tip));
    int32_t side = sdk_number(node, overlay_tooltip_placement);
    if (side == overlay_tooltip_placement_above && sdk_top(point) >= sdk_height(tip) + gap) {
        return sdk_point(left, sdk_top(point) - sdk_height(tip) - gap);
    }
    if (side == overlay_tooltip_placement_start && sdk_left(point) >= sdk_width(tip) + gap) {
        return sdk_point(sdk_left(point) - sdk_width(tip) - gap, middle);
    }
    if (side == overlay_tooltip_placement_end && sdk_left(point) + sdk_width(anchor) + gap + sdk_width(tip) <= room) {
        return sdk_point(sdk_left(point) + sdk_width(anchor) + gap, middle);
    }
    return sdk_point(left, sdk_top(point) + sdk_height(anchor) + gap);
}

enum {
    tip_held = 1,
    tip_put_away = 2
};

static void paint_tip(SdkNode node, SdkPoint point, SdkSize anchor) {
    SdkSize text = sdk_text_size(node, overlay_tooltip_text, sdk_style_caption, overlay_menu_width);
    uint32_t inset = sdk_token(sdk_token_gap);
    SdkSize tip = sdk_size(sdk_width(text) + inset * overlay_halves, sdk_height(text) + inset * overlay_halves);
    SdkPoint corner = tip_corner(node, point, anchor, tip);
    if (sdk_state(node) == tip_held) {
        sdk_layer(node);
    }
    sdk_rect(corner, tip, sdk_box_card);
    SdkPoint inside = sdk_point(sdk_left(corner) + inset, sdk_top(corner) + inset);
    sdk_text_draw_width(node, overlay_tooltip_text, inside, sdk_style_caption | sdk_text_uncut | (uint32_t)overlay_menu_width << sdk_text_width_shift);
}

static void tip_target(SdkNode node, SdkPoint point, SdkSize anchor) {
    uint32_t pad = sdk_token(sdk_token_control_height) >= overlay_touch_target ? sdk_token(sdk_token_gap) : 0;
    uint32_t left = back_off(sdk_left(point), pad);
    uint32_t top = back_off(sdk_top(point), pad);
    uint32_t width = sdk_left(point) + sdk_width(anchor) + pad - left;
    uint32_t height = sdk_top(point) + sdk_height(anchor) + pad - top;
    sdk_focus(node, sdk_point(left, top), sdk_size(width, height));
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(point, anchor, sdk_box_focus_ring);
    }
}

static void announce_tip(SdkNode node, uint32_t state) {
    sdk_a11y(node, sdk_role_tooltip, overlay_tooltip_text);
    sdk_a11y_description(node, overlay_tooltip_text);
    if (state == tip_held) {
        sdk_a11y_state(node, sdk_a11y_has_expanded | sdk_a11y_expanded, sdk_slot_count);
    }
}

static bool tip_hovered(SdkNode node, SdkNode anchor) {
    return sdk_hovered(node) != 0 || sdk_hovered(anchor) != 0;
}

static bool tip_focused(SdkNode node, SdkNode anchor) {
    return sdk_focus_visible(node) != 0 || sdk_focus_visible(anchor) != 0;
}

static bool tip_pressed(SdkNode node, SdkNode anchor) {
    return sdk_pressed(node) != 0 || sdk_pressed(anchor) != 0;
}

uint32_t overlay_tooltip_event(SdkNode node, uint32_t kind, uint32_t argument) {
    SdkNode anchor = sdk_child(node, 0);
    if (kind == sdk_event_context && !tip_hovered(node, anchor)) {
        sdk_set_state(node, tip_held);
        return 1;
    }
    if (overlay_closing(kind, argument) && sdk_state(node) == tip_held) {
        sdk_set_state(node, tip_put_away);
        return 1;
    }
    if (kind == sdk_event_key && argument == sdk_key_escape && tip_focused(node, anchor)) {
        sdk_set_state(node, tip_put_away);
    }
    return 0;
}

void overlay_tooltip_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    if (sdk_child_count(node) == 0) {
        return;
    }
    SdkNode anchor = sdk_child(node, 0);
    SdkSize own = sdk_child_size(anchor);
    sdk_place(anchor, point, own);
    if (sdk_state(node) != 0 && (!overlay_focus_within(node) || tip_pressed(node, anchor))) {
        sdk_set_state(node, 0);
    }
    uint32_t state = sdk_state(node);
    announce_tip(node, state);
    tip_target(node, point, own);
    if (state == tip_held || (state != tip_put_away && (tip_hovered(node, anchor) || tip_focused(node, anchor)))) {
        paint_tip(node, point, own);
    }
}
