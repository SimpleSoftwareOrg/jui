#include "parts.h"

static SdkSize label_size(SdkNode node) {
    return sdk_text_size(node, nav_nav_item_label, sdk_style_caption, 0);
}

static uint32_t minus(uint32_t whole, uint32_t part) {
    return whole > part ? whole - part : 0;
}

static bool in_row(SdkNode node) {
    return (sdk_state(node) & nav_item_row) != 0;
}

static SdkSize row_size(SdkNode node) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    SdkSize label = sdk_text_size(node, nav_nav_item_label, sdk_style_body, 0);
    uint32_t width = padding + icon + sdk_token(sdk_token_gap) + sdk_width(label) + padding;
    return sdk_size(width, nav_more(nav_more(icon, sdk_height(label)) + padding + padding, sdk_token(sdk_token_control_height)));
}

SdkSize nav_item_measure(SdkNode node, SdkSize max) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    SdkSize label = label_size(node);
    (void)max;
    if (in_row(node)) {
        return row_size(node);
    }
    uint32_t width = nav_more(icon, sdk_width(label)) + padding + padding;
    return sdk_size(width, nav_more(icon + sdk_height(label) + padding, sdk_token(sdk_token_control_height)));
}

static uint32_t item_box(SdkNode node) {
    uint32_t state = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    state |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    state |= sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0;
    return (nav_item_selected(node) ? sdk_box_selection : sdk_box_button_borderless) | state << sdk_variant_shift;
}

bool nav_item_selected(SdkNode node) {
    return (sdk_state(node) & nav_item_current) != 0;
}

static void mark_items(SdkNode node, uint32_t slot, uint32_t row) {
    uint32_t route = sdk_text_hash(node, slot);
    bool routed = sdk_text_length(node, slot) > 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        bool current = routed && sdk_text_length(child, nav_nav_item_route) > 0 && sdk_text_hash(child, nav_nav_item_route) == route;
        if (sdk_kind(child) == nav_nav_item) {
            sdk_set_state(child, (current ? nav_item_current : 0) | row);
        }
    }
}

static SdkSize badge_size(SdkNode node) {
    SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_inverse, 0);
    uint32_t inset = sdk_token(sdk_token_gap) / nav_halves;
    return sdk_size(nav_more(sdk_width(text) + inset * nav_halves, sdk_height(text)), sdk_height(text));
}

static void draw_badge(SdkNode node, SdkPoint corner, SdkSize pill) {
    SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_inverse, 0);
    sdk_rect(corner, pill, sdk_box_button_primary | sdk_variant_error << sdk_variant_shift);
    SdkPoint start = sdk_point(sdk_left(corner) + nav_centered(sdk_width(pill), sdk_width(text)), sdk_top(corner));
    uint32_t style = sdk_style_inverse | sdk_tone_on_error << sdk_text_tone_shift;
    sdk_text_draw_width(node, nav_nav_item_badge, start, style | sdk_text_one_line | sdk_text_uncut);
}

static void paint_badge(SdkNode node, SdkPoint icon_corner, uint32_t icon) {
    if (sdk_text_length(node, nav_nav_item_badge) == 0) {
        return;
    }
    SdkSize pill = badge_size(node);
    uint32_t top = sdk_top(icon_corner) > sdk_height(pill) / nav_halves ? sdk_top(icon_corner) - sdk_height(pill) / nav_halves : 0;
    draw_badge(node, sdk_point(sdk_left(icon_corner) + icon - icon / nav_halves / nav_halves, top), pill);
}

static void row_badge(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_text_length(node, nav_nav_item_badge) == 0) {
        return;
    }
    SdkSize pill = badge_size(node);
    uint32_t right = sdk_left(point) + minus(sdk_width(size), sdk_token(sdk_token_control_padding) + sdk_width(pill));
    draw_badge(node, sdk_point(right, sdk_top(point) + nav_centered(sdk_height(size), sdk_height(pill))), pill);
}

static void paint_row(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t left = sdk_left(point) + sdk_token(sdk_token_control_padding);
    uint32_t line = sdk_height(sdk_text_size(node, nav_nav_item_label, sdk_style_body, 0));
    sdk_rect(point, size, item_box(node));
    if (sdk_number(node, nav_nav_item_icon) > 0) {
        SdkPoint corner = sdk_point(left, sdk_top(point) + nav_centered(sdk_height(size), icon));
        sdk_icon(corner, sdk_size(icon, icon), nav_choice(node, nav_nav_item_icon, nav_icon_count), sdk_style_body);
    }
    SdkPoint text = sdk_point(left + icon + sdk_token(sdk_token_gap), sdk_top(point) + nav_centered(sdk_height(size), line));
    sdk_text_draw(node, nav_nav_item_label, text, sdk_style_body | sdk_text_one_line);
    row_badge(node, point, size);
}

static void paint_stacked(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkSize label = label_size(node);
    uint32_t top = sdk_top(point) + nav_centered(sdk_height(size), icon + sdk_height(label));
    uint32_t mark = nav_choice(node, nav_nav_item_icon, nav_icon_count);
    sdk_rect(point, size, item_box(node));
    if (sdk_number(node, nav_nav_item_icon) > 0) {
        sdk_icon(sdk_point(sdk_left(point) + nav_centered(sdk_width(size), icon), top), sdk_size(icon, icon), mark, sdk_style_body);
    }
    uint32_t left = sdk_left(point) + nav_centered(sdk_width(size), sdk_width(label));
    sdk_text_draw_width(node, nav_nav_item_label, sdk_point(left, top + icon), sdk_style_caption | sdk_text_one_line | sdk_width(size) << sdk_text_width_shift);
    paint_badge(node, sdk_point(sdk_left(point) + nav_centered(sdk_width(size), icon), top), icon);
}

void nav_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (in_row(node)) {
        paint_row(node, point, size);
    } else {
        paint_stacked(node, point, size);
    }
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_link, nav_nav_item_label);
    sdk_a11y_state(node, nav_item_selected(node) ? sdk_a11y_current : 0, sdk_slot_count);
    if (sdk_text_length(node, nav_nav_item_badge) > 0) {
        sdk_a11y_description(node, nav_nav_item_badge);
    }
}

static void close_modal_drawer(SdkNode node) {
    SdkNode drawer = sdk_parent(node);
    bool modal = drawer != sdk_node_none && sdk_kind(drawer) == nav_drawer && sdk_number(drawer, nav_drawer_variant) == nav_drawer_variant_modal;
    if (modal) {
        sdk_write_flag(drawer, nav_drawer_open, 0);
    }
}

uint32_t nav_item_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool activate = kind == sdk_event_key && (argument == sdk_key_enter || argument == sdk_key_space);
    if (kind == sdk_event_press) {
        return 1;
    }
    if (kind == sdk_event_release) {
        activate = argument != 0;
    }
    if (activate) {
        nav_go(node);
        (void)sdk_action(node, nav_nav_item_action);
        close_modal_drawer(node);
    }
    return activate ? 1 : 0;
}

static uint32_t bar_layout(void) {
    return nav_stack_word(sdk_axis_horizontal, sdk_justify_space_evenly, sdk_align_stretch);
}

void nav_edge_constrain(SdkNode node, SdkSize max) {
    (void)max;
    sdk_edge(node);
}

SdkSize nav_bar_measure(SdkNode node, SdkSize max) {
    SdkSize items = sdk_stack_measure(node, max, bar_layout());
    return sdk_size(sdk_width(max) < sdk_pack_mask ? sdk_width(max) : sdk_width(items), sdk_height(items));
}

static uint32_t shown_items(SdkNode node) {
    uint32_t shown = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        shown += sdk_child_size(sdk_child(node, i)) != 0 ? 1 : 0;
    }
    return shown;
}

static uint32_t item_share(uint32_t width, uint32_t shown) {
    uint32_t share = shown > 0 ? width / shown : 0;
    return share < nav_bar_item_most ? share : nav_bar_item_most;
}

static void place_shares(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t shown = shown_items(node);
    uint32_t share = item_share(sdk_width(size), shown);
    uint32_t left = sdk_left(point) + nav_centered(sdk_width(size), share * shown);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t width = sdk_child_size(child) != 0 ? share : 0;
        sdk_place(child, sdk_point(left, sdk_top(point)), width != 0 ? sdk_size(width, sdk_height(size)) : 0);
        left += width;
    }
}

void nav_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_surface);
    mark_items(node, nav_nav_bar_route, 0);
    place_shares(node, point, size);
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

static uint32_t column_layout(void) {
    return nav_stack_word(sdk_axis_vertical, sdk_justify_start, sdk_align_stretch);
}

static SdkSize side_measure(SdkNode node, uint32_t width) {
    SdkSize items = sdk_stack_measure(node, sdk_size(width, sdk_pack_mask), column_layout());
    return sdk_size(width, sdk_height(items));
}

static void side_paint(SdkNode node, SdkPoint point, SdkSize size, uint32_t row) {
    uint32_t inset = row != 0 ? sdk_token(sdk_token_padding) : 0;
    sdk_rect(point, size, sdk_box_surface);
    mark_items(node, row != 0 ? nav_drawer_route : nav_navigation_rail_route, row);
    SdkSize inner = sdk_size(sdk_width(size), minus(sdk_height(size), inset));
    sdk_stack_place(node, sdk_point(sdk_left(point), sdk_top(point) + inset), inner, column_layout());
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

SdkSize nav_rail_measure(SdkNode node, SdkSize max) {
    (void)max;
    return side_measure(node, nav_rail_width);
}

void nav_rail_paint(SdkNode node, SdkPoint point, SdkSize size) {
    side_paint(node, point, size, 0);
}

static bool drawer_modal(SdkNode node) {
    return sdk_number(node, nav_drawer_variant) == nav_drawer_variant_modal;
}

static bool drawer_shown(SdkNode node) {
    return !drawer_modal(node) || sdk_number(node, nav_drawer_open) != 0;
}

SdkSize nav_drawer_measure(SdkNode node, SdkSize max) {
    if (!drawer_shown(node)) {
        return 0;
    }
    (void)max;
    SdkSize items = side_measure(node, nav_drawer_width);
    return sdk_size(sdk_width(items), sdk_height(items) + sdk_token(sdk_token_padding));
}

void nav_drawer_constrain(SdkNode node, SdkSize max) {
    bool shown = drawer_shown(node) && max != 0;
    if (shown && drawer_modal(node)) {
        sdk_overlay(node, sdk_overlay_modal);
        sdk_focus_scope(node, 1);
    }
    mark_items(node, nav_drawer_route, nav_item_row);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (shown) {
            sdk_constrain(sdk_child(node, i), sdk_size(nav_drawer_width, sdk_height(max)));
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

void nav_drawer_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!drawer_shown(node)) {
        return;
    }
    SdkSize panel = drawer_modal(node) ? sdk_size((sdk_width(size) < nav_drawer_width ? sdk_width(size) : nav_drawer_width), sdk_height(size)) : size;
    side_paint(node, point, panel, nav_item_row);
    if (drawer_modal(node)) {
        sdk_overlay_box(node, point, panel, sdk_box_surface);
    }
}

uint32_t nav_drawer_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool closing = kind == sdk_event_dismiss || (kind == sdk_event_key && argument == sdk_key_escape);
    if (!drawer_modal(node) || !drawer_shown(node) || !closing) {
        return 0;
    }
    sdk_write_flag(node, nav_drawer_open, 0);
    return 1;
}
