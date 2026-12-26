#include "parts.h"

static uint32_t child_inset(SdkNode child) {
    return sdk_kind(child) == nav_nav_item || sdk_child_count(child) > 0 ? 0 : sdk_token(sdk_token_control_padding);
}

static void align_rest(SdkNode node, SdkPoint point) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        if (size == 0) {
            continue;
        }
        uint32_t inset = child_inset(child);
        sdk_place(child, sdk_point(sdk_left(point) + inset, top), sdk_size(nav_minus(sdk_width(size), inset * nav_halves), sdk_height(size)));
        top += sdk_height(size) + sdk_token(sdk_token_gap);
    }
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
    SdkSize items = nav_side_measure(node, nav_drawer_width);
    return sdk_size(sdk_width(items), sdk_height(items) + sdk_token(sdk_token_padding) * nav_halves);
}

void nav_drawer_constrain(SdkNode node, SdkSize max) {
    bool shown = drawer_shown(node) && max != 0;
    if (shown && drawer_modal(node)) {
        sdk_overlay(node, sdk_overlay_modal);
        sdk_focus_scope(node, 1);
    }
    nav_mark_items(node, nav_drawer_route, nav_item_row);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (shown) {
            uint32_t aside = sdk_token(sdk_token_gap) + child_inset(sdk_child(node, i));
            sdk_constrain(sdk_child(node, i), sdk_size(nav_drawer_width - aside * nav_halves, sdk_height(max)));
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
    uint32_t width = modal ? nav_less(sdk_width(size), nav_drawer_width) : sdk_width(size);
    uint32_t side = sdk_token(sdk_token_gap);
    uint32_t inset = sdk_token(sdk_token_padding);
    SdkSize panel = sdk_size(width, sdk_height(size));
    SdkPoint start = sdk_point(sdk_left(point) + side, sdk_top(point) + inset);
    sdk_rect(point, panel, sdk_box_surface);
    nav_mark_items(node, nav_drawer_route, nav_item_row);
    nav_side_paint(node, start, sdk_size(nav_minus(width, side * nav_halves), nav_minus(sdk_height(size), inset)));
    align_rest(node, start);
    if (modal) {
        sdk_overlay_box(node, point, panel, sdk_box_surface);
    }
    if (modal && sdk_height(nav_drawer_measure(node, size)) > sdk_height(size)) {
        sdk_scroll(node, point + sdk_point(0, inset), sdk_size(width, nav_minus(sdk_height(size), inset * nav_halves)), sdk_axis_vertical);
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
