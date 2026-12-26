#include "parts.h"

void nav_mark_items(SdkNode node, uint32_t slot, uint32_t row) {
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
    sdk_rect(point, sdk_size(sdk_width(size), sdk_token(sdk_token_border_width)), sdk_box_divider);
    nav_mark_items(node, nav_nav_bar_route, 0);
    place_shares(node, point, size);
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

uint32_t nav_child_inset(SdkNode child) {
    return sdk_kind(child) == nav_nav_item || sdk_child_count(child) > 0 ? 0 : sdk_token(sdk_token_control_padding);
}

static uint32_t walk_group(SdkNode node, SdkPoint start, uint32_t width, uint32_t flags) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t count = sdk_child_count(node);
    uint32_t used = 0;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < count; i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        bool item = sdk_kind(child) == nav_nav_item;
        if (size == 0 || (item && sdk_number(child, nav_nav_item_foot) != 0) != ((flags & nav_side_foot) != 0)) {
            continue;
        }
        used += seen++ != 0 ? ((flags & nav_item_dense) != 0 && item ? gap / nav_halves : gap) : 0;
        if (width != 0) {
            uint32_t inset = (flags & nav_side_inset) != 0 && !item && sdk_child_count(child) == 0 ? sdk_token(sdk_token_control_padding) : 0;
            sdk_place(child, sdk_point(sdk_left(start) + inset, sdk_top(start) + used), sdk_size(nav_minus(width, inset * nav_halves), sdk_height(size)));
        }
        used += sdk_height(size);
    }
    return used;
}

uint32_t nav_side_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t flags) {
    uint32_t head = 0;
    uint32_t foot = 0;
    uint32_t width = sdk_width(size);
    uint32_t between = 0;
    for (uint32_t step = 0; step < (width != 0 ? 3u : 2u); step++) {
        uint32_t top = step == 2 ? nav_more(head + between, nav_minus(sdk_height(size), foot)) : 0;
        uint32_t used = walk_group(node, sdk_point(sdk_left(point), sdk_top(point) + top), step == 1 ? 0 : width, flags | (step != 0 ? nav_side_foot : 0));
        if (step == 0) {
            head = used;
        } else if (step == 1) {
            foot = used;
            between = head != 0 && foot != 0 ? sdk_token(sdk_token_gap) >> ((flags & nav_item_dense) != 0 ? 1 : 0) : 0;
        }
    }
    if (width != 0) {
        sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
        if (foot != 0) {
            sdk_a11y_state(node, sdk_a11y_drawn_order, sdk_slot_count);
        }
    }
    return head + between + foot;
}

SdkSize nav_rail_measure(SdkNode node, SdkSize max) {
    (void)max;
    uint32_t width = nav_more(sdk_token(sdk_token_font_size_caption) * nav_rail_letters, nav_rail_width);
    return sdk_size(width, nav_side_place(node, 0, 0, 0));
}

void nav_rail_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_surface);
    nav_mark_items(node, nav_navigation_rail_route, 0);
    (void)nav_side_place(node, point, size, 0);
}
