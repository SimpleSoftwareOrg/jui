#include "parts.h"

enum {
    nav_drawer_font_base = 16,
    nav_drawer_peek = 48
};

static bool drawer_modal(SdkNode node) {
    return sdk_number(node, nav_drawer_variant) == nav_drawer_variant_modal;
}

static bool drawer_shown(SdkNode node) {
    return !drawer_modal(node) || sdk_number(node, nav_drawer_open) != 0;
}

static uint32_t drawer_width(SdkNode node, uint32_t room) {
    if (!drawer_modal(node)) {
        return nav_drawer_width;
    }
    uint32_t grown = nav_drawer_width * sdk_token(sdk_token_font_size_body) / nav_drawer_font_base;
    return nav_more(nav_less(grown, nav_minus(room, nav_drawer_peek)), nav_drawer_width);
}

static uint32_t drawer_flags(SdkNode node) {
    return nav_item_row | (sdk_number(node, nav_drawer_dense) != 0 ? nav_item_dense : 0);
}

SdkSize nav_drawer_measure(SdkNode node, SdkSize max) {
    if (!drawer_shown(node)) {
        return 0;
    }
    uint32_t width = drawer_width(node, sdk_width(max));
    uint32_t flags = drawer_flags(node);
    return sdk_size(width, nav_side_place(node, 0, 0, flags) + sdk_token(sdk_token_padding) * nav_halves);
}

void nav_drawer_constrain(SdkNode node, SdkSize max) {
    bool shown = drawer_shown(node) && max != 0;
    if (shown && drawer_modal(node)) {
        sdk_overlay(node, sdk_overlay_modal);
        sdk_focus_scope(node, 1);
    }
    if (shown) {
        nav_mark_items(node, nav_drawer_route, drawer_flags(node));
    }
    uint32_t width = drawer_width(node, sdk_width(max));
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (shown) {
            uint32_t aside = sdk_token(sdk_token_gap) + nav_child_inset(sdk_child(node, i));
            sdk_constrain(sdk_child(node, i), sdk_size(width - aside * nav_halves, sdk_height(max)));
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

void nav_drawer_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!drawer_shown(node)) {
        return;
    }
    bool modal = drawer_modal(node);
    uint32_t width = modal ? nav_less(sdk_width(size), drawer_width(node, sdk_width(size))) : sdk_width(size);
    uint32_t side = sdk_token(sdk_token_gap);
    uint32_t inset = sdk_token(sdk_token_padding);
    uint32_t flags = drawer_flags(node);
    SdkSize panel = sdk_size(width, sdk_height(size));
    sdk_rect(point, panel, sdk_box_surface);
    nav_mark_items(node, nav_drawer_route, flags);
    SdkSize room = sdk_size(nav_minus(width, side * nav_halves), nav_minus(sdk_height(size), inset * nav_halves));
    (void)nav_side_place(node, sdk_point(sdk_left(point) + side, sdk_top(point) + inset), room,
                         flags | nav_side_inset | (modal ? nav_side_dialog : 0));
    if (modal) {
        sdk_overlay_box(node, point, panel, sdk_box_surface);
        sdk_scroll(node, point, sdk_size(width, nav_minus(sdk_height(size), inset)), sdk_axis_vertical);
    }
}

uint32_t nav_drawer_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool closing = kind == sdk_event_dismiss || (kind == sdk_event_key && argument == sdk_key_escape);
    if (!drawer_modal(node) || !drawer_shown(node) || !closing) {
        return 0;
    }
    sdk_history_quiet(node);
    sdk_write_flag(node, nav_drawer_open, 0);
    return 1;
}
