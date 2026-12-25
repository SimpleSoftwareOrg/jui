#include "parts.h"

static bool in_row(SdkNode node) {
    return (sdk_state(node) & nav_item_row) != 0;
}

static bool selected(SdkNode node) {
    return (sdk_state(node) & nav_item_current) != 0;
}

static uint32_t words_of(SdkNode node) {
    if (selected(node)) {
        return in_row(node) ? sdk_style_chosen : sdk_style_chosen_caption;
    }
    return in_row(node) ? sdk_style_body : sdk_style_caption;
}

static SdkSize label_size(SdkNode node) {
    return sdk_text_size(node, nav_nav_item_label, words_of(node), 0);
}

SdkSize nav_item_measure(SdkNode node, SdkSize max) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t beside = icon + sdk_token(sdk_token_gap);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    SdkSize label = label_size(node);
    bool row = in_row(node);
    (void)max;
    uint32_t width = row ? beside + sdk_width(label) : nav_more(icon, sdk_width(label));
    uint32_t height = row ? nav_more(icon, sdk_height(label)) + padding : beside + sdk_height(label);
    return sdk_size(width + padding + padding, nav_more(height + padding, sdk_token(sdk_token_control_height)));
}

static uint32_t ground_of(SdkNode node) {
    uint32_t state = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    state |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    state |= sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0;
    uint32_t row = selected(node) ? sdk_box_mark : sdk_box_item;
    return (in_row(node) ? row : sdk_box_button_borderless) | state << sdk_variant_shift;
}

typedef struct {
    SdkPoint sign;
    SdkPoint label;
    SdkPoint badge;
    SdkSize pill;
} ItemPlan;

static SdkSize badge_size(SdkNode node) {
    SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_badge, 0);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t height = nav_minus(sdk_height(text), gap / nav_halves);
    return sdk_size(nav_more(sdk_width(text) + gap, height), height);
}

static void place_row(ItemPlan *plan, SdkPoint point, SdkSize size, SdkSize label) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t left = sdk_left(point) + padding;
    uint32_t right = sdk_left(point) + nav_minus(sdk_width(size), padding + sdk_width(plan->pill));
    plan->sign = sdk_point(left, sdk_top(point) + nav_centered(sdk_height(size), icon));
    plan->label = sdk_point(left + icon + sdk_token(sdk_token_gap), sdk_top(point) + nav_centered(sdk_height(size), sdk_height(label)));
    plan->badge = sdk_point(right, sdk_top(point) + nav_centered(sdk_height(size), sdk_height(plan->pill)));
}

static void place_stacked(ItemPlan *plan, SdkPoint point, SdkSize size, SdkSize label) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t lift = gap / nav_badge_lift;
    uint32_t left = sdk_left(point) + nav_centered(sdk_width(size), icon);
    uint32_t top = sdk_top(point) + nav_centered(sdk_height(size), icon + gap + sdk_height(label));
    plan->sign = sdk_point(left, top + gap / nav_halves);
    plan->label = sdk_point(sdk_left(point) + nav_centered(sdk_width(size), sdk_width(label)), top + icon + gap);
    plan->badge = sdk_point(left + icon - lift / nav_halves, nav_minus(top, lift));
}

static void paint_ring(SdkPoint sign, SdkPoint point, SdkSize size) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t width = nav_less(icon * nav_halves + gap, sdk_width(size));
    uint32_t left = sdk_left(point) + nav_centered(sdk_width(size), width);
    sdk_rect(sdk_point(left, sdk_top(sign) - gap / nav_halves), sdk_size(width, icon + gap), sdk_box_mark_sign);
}

static void paint_sign(SdkNode node, SdkPoint corner) {
    uint32_t side = sdk_token(sdk_token_icon_size);
    int32_t icon = sdk_number(node, nav_nav_item_icon);
    if (icon > 0) {
        uint32_t style = selected(node) ? sdk_style_chosen : sdk_style_body;
        sdk_icon(corner, sdk_size(side, side), icon <= nav_icon_count ? (uint32_t)icon - 1 : 0, style);
    }
}

static void paint_badge(SdkNode node, SdkPoint corner, SdkSize pill) {
    if (sdk_text_length(node, nav_nav_item_badge) == 0) {
        return;
    }
    SdkSize text = sdk_text_size(node, nav_nav_item_badge, sdk_style_badge, 0);
    uint32_t above = (sdk_height(text) - sdk_height(pill)) / nav_halves;
    sdk_rect(corner, pill, sdk_box_button_primary | sdk_variant_error << sdk_variant_shift);
    SdkPoint start = sdk_point(sdk_left(corner) + nav_centered(sdk_width(pill), sdk_width(text)), nav_minus(sdk_top(corner), above));
    uint32_t style = sdk_style_badge | sdk_tone_on_error << sdk_text_tone_shift;
    sdk_text_draw_width(node, nav_nav_item_badge, start, style | sdk_text_one_line | sdk_text_uncut);
    sdk_a11y_description(node, nav_nav_item_badge);
}

void nav_item_paint(SdkNode node, SdkPoint point, SdkSize size) {
    ItemPlan plan;
    plan.pill = badge_size(node);
    sdk_rect(point, size, ground_of(node));
    if (in_row(node)) {
        place_row(&plan, point, size, label_size(node));
    } else {
        place_stacked(&plan, point, size, label_size(node));
        if (selected(node)) {
            paint_ring(plan.sign, point, size);
        }
    }
    paint_sign(node, plan.sign);
    uint32_t room = sdk_left(point) + sdk_width(size) - sdk_left(plan.label);
    sdk_text_draw_width(node, nav_nav_item_label, plan.label, words_of(node) | sdk_text_one_line | room << sdk_text_width_shift);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_link, nav_nav_item_label);
    sdk_a11y_state(node, selected(node) ? sdk_a11y_current : 0, sdk_slot_count);
    paint_badge(node, plan.badge, plan.pill);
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
