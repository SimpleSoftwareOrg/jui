#include "parts.h"

typedef struct {
    uint32_t shown;
    uint32_t widest;
    uint32_t chosen_word;
    SdkNode chosen;
} BarScan;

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

static uint32_t item_share(uint32_t width, uint32_t shown) {
    uint32_t share = shown > 0 ? width / shown : 0;
    return share < nav_bar_item_most ? share : nav_bar_item_most;
}

static void bar_scan(SdkNode node, uint32_t count, BarScan *scan) {
    *scan = (BarScan){.chosen = sdk_node_none};
    for (uint32_t i = 0; i < count; i++) {
        SdkNode child = sdk_child(node, i);
        if (sdk_child_size(child) == 0) {
            continue;
        }
        uint32_t state = sdk_state(child);
        bool current = (state & nav_item_current) != 0;
        uint32_t style = current ? sdk_style_chosen_caption | sdk_text_strong : sdk_style_caption;
        uint32_t word = (state & nav_item_bar) != 0 ? sdk_width(sdk_text_size(child, nav_nav_item_label, style, 0)) : 0;
        scan->shown++;
        scan->widest = nav_more(scan->widest, word);
        if (current && scan->chosen == sdk_node_none) {
            scan->chosen = child;
            scan->chosen_word = word;
        }
    }
}

static uint32_t chosen_room(uint32_t width, uint32_t shown, uint32_t word, uint32_t equal) {
    uint32_t others = (shown - 1) * nav_bar_item_least;
    if (width < others + nav_bar_item_least) {
        return equal;
    }
    return nav_more(nav_less(word + sdk_token(sdk_token_gap) * nav_halves, width - others), nav_bar_item_least);
}

static void place_child(SdkNode child, SdkPoint spot, SdkSize box, bool overflow) {
    uint32_t state = overflow && box != 0 ? sdk_state(child) : 0;
    if ((state & (nav_item_bar | nav_item_current)) == nav_item_bar) {
        sdk_set_state(child, state | nav_item_icon_only);
    }
    sdk_place(child, spot, box);
}

static void place_shares(SdkNode node, SdkPoint point, SdkSize size) {
    BarScan scan;
    uint32_t count = sdk_child_count(node);
    uint32_t width = sdk_width(size);
    bar_scan(node, count, &scan);
    uint32_t equal = item_share(width, scan.shown);
    bool overflow = scan.shown > 0 && scan.widest > nav_minus(equal, sdk_token(sdk_token_gap));
    bool split = overflow && scan.chosen != sdk_node_none;
    uint32_t picked = split ? chosen_room(width, scan.shown, scan.chosen_word, equal) : equal;
    uint32_t rest = split ? item_share(width - picked, scan.shown - 1) : equal;
    uint32_t left = sdk_left(point) + nav_centered(width, scan.shown > 0 ? picked + rest * (scan.shown - 1) : 0);
    for (uint32_t i = 0; i < count; i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t part = sdk_child_size(child) != 0 ? (child == scan.chosen ? picked : rest) : 0;
        place_child(child, sdk_point(left, sdk_top(point)), part != 0 ? sdk_size(part, sdk_height(size)) : 0, overflow);
        left += part;
    }
}

void nav_bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_rect(point, size, sdk_box_surface);
    sdk_rect(point, sdk_size(sdk_width(size), sdk_token(sdk_token_border_width)), sdk_box_divider);
    nav_mark_items(node, nav_nav_bar_route, nav_item_bar);
    place_shares(node, point, size);
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

uint32_t nav_child_inset(SdkNode child) {
    return sdk_kind(child) == nav_nav_item || sdk_child_count(child) > 0 ? 0 : sdk_token(sdk_token_control_padding);
}

enum {
    nav_side_measure_foot = 1,
    nav_side_place_foot = 2,
    nav_side_steps = 3
};

static void place_side_child(SdkNode child, SdkPoint start, uint32_t width, uint32_t flags) {
    SdkSize size = sdk_child_size(child);
    uint32_t inset = (flags & nav_side_inset) != 0 ? nav_child_inset(child) : 0;
    sdk_place(child, sdk_point(sdk_left(start) + inset, sdk_top(start)), sdk_size(nav_minus(width, inset * nav_halves), sdk_height(size)));
}

static uint32_t walk_group(SdkNode node, SdkPoint start, uint32_t width, uint32_t flags) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t used = 0;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        bool item = sdk_kind(child) == nav_nav_item;
        if (size == 0 || (item && sdk_number(child, nav_nav_item_foot) != 0) != ((flags & nav_side_foot) != 0)) {
            continue;
        }
        used += seen != 0 ? ((flags & nav_item_dense) != 0 && item ? gap / nav_halves : gap) : 0;
        seen++;
        if (width != 0) {
            place_side_child(child, sdk_point(sdk_left(start), sdk_top(start) + used), width, flags);
        }
        used += sdk_height(size);
    }
    return used;
}

static uint32_t side_between(uint32_t head, uint32_t foot, uint32_t flags) {
    uint32_t shift = (flags & nav_item_dense) != 0 ? 1 : 0;
    return head != 0 && foot != 0 ? sdk_token(sdk_token_gap) >> shift : 0;
}

static void side_access(SdkNode node, uint32_t foot) {
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
    if (foot != 0) {
        sdk_a11y_state(node, sdk_a11y_drawn_order, sdk_slot_count);
    }
}

uint32_t nav_side_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t flags) {
    uint32_t head = 0;
    uint32_t foot = 0;
    uint32_t width = sdk_width(size);
    uint32_t steps = width != 0 ? nav_side_steps : nav_side_place_foot;
    for (uint32_t step = 0; step < steps; step++) {
        uint32_t top = step == nav_side_place_foot ? nav_more(head + side_between(head, foot, flags), nav_minus(sdk_height(size), foot)) : 0;
        uint32_t used = walk_group(node, sdk_point(sdk_left(point), sdk_top(point) + top), step == nav_side_measure_foot ? 0 : width,
                                   flags | (step != 0 ? nav_side_foot : 0));
        head = step == 0 ? used : head;
        foot = step == nav_side_measure_foot ? used : foot;
    }
    if (width != 0) {
        side_access(node, foot);
    }
    return head + side_between(head, foot, flags) + foot;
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
