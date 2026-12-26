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

static bool is_foot(SdkNode child) {
    return sdk_kind(child) == nav_nav_item && sdk_number(child, nav_nav_item_foot) != 0;
}

static uint32_t space_before(bool dense, SdkNode child) {
    uint32_t gap = sdk_token(sdk_token_gap);
    return dense && sdk_kind(child) == nav_nav_item ? gap / nav_halves : gap;
}

static uint32_t between_groups(bool dense, uint32_t head, uint32_t foot) {
    uint32_t gap = sdk_token(sdk_token_gap);
    return head > 0 && foot > 0 ? (dense ? gap / nav_halves : gap) : 0;
}

static uint32_t group_height(SdkNode node, bool dense, bool foot) {
    uint32_t total = 0;
    bool started = false;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        if (size == 0 || is_foot(child) != foot) {
            continue;
        }
        total += (started ? space_before(dense, child) : 0) + sdk_height(size);
        started = true;
    }
    return total;
}

static void place_group(SdkNode node, SdkPoint start, uint32_t width, uint32_t flags) {
    bool dense = (flags & nav_item_dense) != 0;
    bool foot = (flags & nav_side_foot) != 0;
    uint32_t top = sdk_top(start);
    bool started = false;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        if (size == 0 || is_foot(child) != foot) {
            continue;
        }
        top += started ? space_before(dense, child) : 0;
        uint32_t inset = (flags & nav_side_inset) != 0 ? nav_child_inset(child) : 0;
        sdk_place(child, sdk_point(sdk_left(start) + inset, top), sdk_size(nav_minus(width, inset * nav_halves), sdk_height(size)));
        top += sdk_height(size);
        started = true;
    }
}

uint32_t nav_side_height(SdkNode node, bool dense) {
    uint32_t head = group_height(node, dense, false);
    uint32_t foot = group_height(node, dense, true);
    return head + between_groups(dense, head, foot) + foot;
}

void nav_side_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t flags) {
    bool dense = (flags & nav_item_dense) != 0;
    uint32_t head = group_height(node, dense, false);
    uint32_t foot = group_height(node, dense, true);
    uint32_t foot_top = sdk_top(point) + nav_more(head + between_groups(dense, head, foot), nav_minus(sdk_height(size), foot));
    place_group(node, point, sdk_width(size), flags);
    place_group(node, sdk_point(sdk_left(point), foot_top), sdk_width(size), flags | nav_side_foot);
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
    if (foot > 0) {
        sdk_a11y_state(node, sdk_a11y_drawn_order, sdk_slot_count);
    }
}

SdkSize nav_rail_measure(SdkNode node, SdkSize max) {
    (void)max;
    uint32_t width = nav_more(sdk_token(sdk_token_font_size_caption) * nav_rail_letters, nav_rail_width);
    return sdk_size(width, nav_side_height(node, false));
}

void nav_rail_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_surface);
    nav_mark_items(node, nav_navigation_rail_route, 0);
    nav_side_place(node, point, size, 0);
}
