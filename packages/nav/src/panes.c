#include "parts.h"

enum {
    panes_wide_min = 900,
    panes_list_default = 384,
    panes_list_min = 240,
    panes_list_max = 560,
    panes_text_base = 14,
    panes_empty_index = 2
};

typedef struct {
    uint32_t count;
    uint32_t first;
    uint32_t second;
    uint32_t left;
    uint32_t air;
    uint32_t border;
    bool chosen;
    bool wide;
} PanesPlan;

static uint32_t panes_list_width(SdkNode node, uint32_t width, uint32_t border) {
    int32_t raw = sdk_number(node, nav_list_detail_list_width);
    uint32_t base = raw == 0 ? panes_list_default : (raw < panes_list_min ? panes_list_min : nav_less((uint32_t)raw, panes_list_max));
    uint32_t font = nav_more(sdk_token(sdk_token_font_size_body), panes_text_base);
    return nav_less(base * font / panes_text_base, nav_minus(width, border) / nav_halves);
}

static uint32_t panes_air(const PanesPlan *plan) {
    uint32_t air = sdk_token(sdk_token_card_padding);
    return plan->wide && plan->count > 1 ? air : 0;
}

static void panes_plan(SdkNode node, SdkSize size, PanesPlan *plan) {
    uint32_t width = sdk_width(size);
    plan->count = sdk_child_count(node);
    plan->chosen = sdk_text_length(node, nav_list_detail_chosen) > 0;
    plan->wide = width >= panes_wide_min && width < sdk_pack_mask;
    plan->border = plan->wide ? sdk_token(sdk_token_border_width) : 0;
    plan->left = plan->wide ? panes_list_width(node, width, plan->border) : width;
    plan->first = !plan->wide && plan->chosen && plan->count > 1 ? 1 : 0;
    uint32_t right = plan->chosen ? 1 : panes_empty_index;
    plan->second = plan->wide && plan->count > right ? right : sdk_node_none;
    plan->air = panes_air(plan);
}

void nav_panes_constrain(SdkNode node, SdkSize max) {
    PanesPlan plan;
    panes_plan(node, max, &plan);
    uint32_t rest = nav_minus(sdk_width(max), plan.left + plan.border);
    for (uint32_t i = 0; i < plan.count; i++) {
        SdkNode child = sdk_child(node, i);
        if (i == plan.first || i == plan.second) {
            uint32_t room = i == plan.first ? plan.left : rest;
            sdk_constrain(child, sdk_size(nav_minus(room, plan.air), sdk_height(max)));
        } else {
            sdk_hide(child);
        }
    }
}

SdkSize nav_panes_measure(SdkNode node, SdkSize max) {
    PanesPlan plan;
    panes_plan(node, max, &plan);
    SdkSize one = sdk_child_size(sdk_child(node, plan.first));
    SdkSize two = plan.second != sdk_node_none ? sdk_child_size(sdk_child(node, plan.second)) : 0;
    uint32_t width = sdk_width(max);
    return sdk_size(width < sdk_pack_mask ? width : nav_less(sdk_width(one), panes_wide_min - 1), nav_more(sdk_height(one), sdk_height(two)));
}

static void panes_paint_wide(SdkNode node, SdkPoint point, SdkSize size, const PanesPlan *plan) {
    uint32_t off = plan->left + plan->border;
    uint32_t height = sdk_height(size);
    if (plan->air != 0) {
        sdk_rect(point + sdk_point(plan->left, 0), sdk_size(plan->border, height), sdk_box_divider);
    }
    if (plan->second != sdk_node_none) {
        uint32_t edge = off + plan->air;
        sdk_place(sdk_child(node, plan->second), point + sdk_point(edge, 0), sdk_size(nav_minus(sdk_width(size), edge), height));
    }
}

void nav_panes_paint(SdkNode node, SdkPoint point, SdkSize size) {
    PanesPlan plan;
    panes_plan(node, size, &plan);
    if (plan.wide && plan.chosen) {
        sdk_open_item(node, nav_list_detail_chosen);
    }
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t reach = plan.wide ? gap : 0;
    uint32_t before = nav_less(reach, sdk_left(point));
    sdk_clip(node, point - sdk_point(before, 0), size + sdk_size(before + reach, 0));
    sdk_place(sdk_child(node, plan.first), point, sdk_size(nav_minus(plan.left, plan.air), sdk_height(size)));
    panes_paint_wide(node, point, size, &plan);
    bool closes = plan.first != 0 && sdk_writes(node, nav_list_detail_chosen) != 0;
    sdk_set_state(node, closes ? 1 : 0);
    if (closes) {
        sdk_escape_target(node);
    }
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

uint32_t nav_panes_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind != sdk_event_key || argument != sdk_key_escape || sdk_state(node) == 0) {
        return 0;
    }
    sdk_scratch_clear();
    sdk_history_quiet(node);
    sdk_write_text(node, nav_list_detail_chosen, sdk_ref_scratch);
    return 1;
}
