#include "parts.h"

enum {
    panes_wide_min = 900,
    panes_list_default = 384,
    panes_list_min = 240,
    panes_list_max = 560,
    panes_text_base = 14,
    panes_empty_index = 2,
    panes_narrow_bit = 1
};

typedef struct {
    uint32_t count;
    uint32_t first;
    uint32_t second;
    uint32_t left;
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

static void panes_plan(SdkNode node, SdkSize size, PanesPlan *plan) {
    uint32_t width = sdk_width(size);
    plan->count = sdk_child_count(node);
    plan->chosen = sdk_text_length(node, nav_list_detail_chosen) > 0;
    plan->wide = width >= panes_wide_min;
    plan->border = plan->wide ? sdk_token(sdk_token_border_width) : 0;
    plan->left = plan->wide ? panes_list_width(node, width, plan->border) : width;
    plan->first = !plan->wide && plan->chosen && plan->count > 1 ? 1 : 0;
    uint32_t right = plan->chosen ? 1 : panes_empty_index;
    plan->second = plan->wide && plan->count > right ? right : sdk_node_none;
}

void nav_panes_constrain(SdkNode node, SdkSize max) {
    PanesPlan plan;
    panes_plan(node, max, &plan);
    uint32_t rest = nav_minus(sdk_width(max), plan.left + plan.border);
    for (uint32_t i = 0; i < plan.count; i++) {
        SdkNode child = sdk_child(node, i);
        if (i == plan.first || i == plan.second) {
            sdk_constrain(child, sdk_size(i == plan.first ? plan.left : rest, sdk_height(max)));
        } else {
            sdk_hide(child);
        }
    }
}

SdkSize nav_panes_measure(SdkNode node, SdkSize max) {
    PanesPlan plan;
    panes_plan(node, max, &plan);
    if (plan.count == 0) {
        return 0;
    }
    SdkSize one = sdk_child_size(sdk_child(node, plan.first));
    SdkSize two = plan.second != sdk_node_none ? sdk_child_size(sdk_child(node, plan.second)) : 0;
    uint32_t width = sdk_width(max);
    uint32_t natural = plan.wide ? plan.left + plan.border + sdk_width(two) : sdk_width(one);
    return sdk_size(width < sdk_pack_mask ? width : natural, nav_more(sdk_height(one), sdk_height(two)));
}

static void panes_paint_wide(SdkNode node, SdkPoint point, SdkSize size, const PanesPlan *plan) {
    uint32_t off = plan->left + plan->border;
    uint32_t height = sdk_height(size);
    if (plan->wide && plan->count > 1) {
        sdk_rect(point + sdk_point(plan->left, 0), sdk_size(plan->border, height), sdk_box_divider);
    }
    if (plan->second != sdk_node_none) {
        sdk_place(sdk_child(node, plan->second), point + sdk_point(off, 0), sdk_size(nav_minus(sdk_width(size), off), height));
    }
}

void nav_panes_paint(SdkNode node, SdkPoint point, SdkSize size) {
    PanesPlan plan;
    panes_plan(node, size, &plan);
    sdk_clip(node, point, size);
    sdk_set_state(node, plan.wide ? 0 : panes_narrow_bit);
    if (plan.count > 0) {
        sdk_place(sdk_child(node, plan.first), point, sdk_size(plan.left, sdk_height(size)));
    }
    panes_paint_wide(node, point, size, &plan);
    if (!plan.wide && plan.count > 1 && plan.chosen && sdk_writes(node, nav_list_detail_chosen) != 0) {
        sdk_escape_target(node);
    }
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

uint32_t nav_panes_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool close = kind == sdk_event_key && argument == sdk_key_escape && (sdk_state(node) & panes_narrow_bit) != 0;
    if (!close || sdk_child_count(node) < panes_empty_index || sdk_text_length(node, nav_list_detail_chosen) == 0) {
        return 0;
    }
    if (sdk_writes(node, nav_list_detail_chosen) == 0) {
        return 0;
    }
    sdk_scratch_clear();
    sdk_write_text(node, nav_list_detail_chosen, sdk_ref_scratch);
    return 1;
}
