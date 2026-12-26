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

static bool panes_chosen(SdkNode node) {
    return sdk_text_length(node, nav_list_detail_chosen) > 0;
}

static bool panes_wide(SdkSize size) {
    return sdk_width(size) >= panes_wide_min;
}

static uint32_t panes_right(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    if (panes_chosen(node)) {
        return count > 1 ? 1 : sdk_node_none;
    }
    return count > panes_empty_index ? panes_empty_index : sdk_node_none;
}

static uint32_t panes_only(SdkNode node) {
    return panes_chosen(node) && sdk_child_count(node) > 1 ? 1 : 0;
}

static uint32_t panes_list_width(SdkNode node, uint32_t width) {
    int32_t raw = sdk_number(node, nav_list_detail_list_width);
    uint32_t clamped = raw < 0 ? panes_list_min : nav_more(panes_list_min, nav_less((uint32_t)raw, panes_list_max));
    uint32_t base = raw == 0 ? panes_list_default : clamped;
    uint32_t font = sdk_token(sdk_token_font_size_body);
    uint32_t grown = font > panes_text_base ? base * font / panes_text_base : base;
    return nav_less(grown, nav_minus(width, sdk_token(sdk_token_border_width)) / nav_halves);
}

static uint32_t panes_detail_width(uint32_t width, uint32_t list_width) {
    return nav_minus(width, list_width + sdk_token(sdk_token_border_width));
}

static void constrain_wide(SdkNode node, SdkSize max) {
    uint32_t count = sdk_child_count(node);
    uint32_t list_width = panes_list_width(node, sdk_width(max));
    uint32_t right = panes_right(node);
    uint32_t detail_width = panes_detail_width(sdk_width(max), list_width);
    for (uint32_t i = 0; i < count; i++) {
        if (i == 0) {
            sdk_constrain(sdk_child(node, i), sdk_size(list_width, sdk_height(max)));
        } else if (i == right) {
            sdk_constrain(sdk_child(node, i), sdk_size(detail_width, sdk_height(max)));
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

static void constrain_narrow(SdkNode node, SdkSize max) {
    uint32_t count = sdk_child_count(node);
    uint32_t only = panes_only(node);
    for (uint32_t i = 0; i < count; i++) {
        if (i == only) {
            sdk_constrain(sdk_child(node, i), max);
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

void nav_panes_constrain(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) == 0) {
        return;
    }
    if (panes_wide(max)) {
        constrain_wide(node, max);
    } else {
        constrain_narrow(node, max);
    }
}

SdkSize nav_panes_measure(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) == 0) {
        return 0;
    }
    bool bounded = sdk_width(max) < sdk_pack_mask;
    if (!panes_wide(max)) {
        SdkSize shown = sdk_child_size(sdk_child(node, panes_only(node)));
        return sdk_size(nav_more(sdk_width(shown), bounded ? sdk_width(max) : 0), sdk_height(shown));
    }
    SdkSize list_size = sdk_child_size(sdk_child(node, 0));
    uint32_t right = panes_right(node);
    SdkSize right_size = right != sdk_node_none ? sdk_child_size(sdk_child(node, right)) : 0;
    uint32_t width = bounded ? sdk_width(max) : panes_list_width(node, sdk_width(max)) + sdk_token(sdk_token_border_width) + sdk_width(right_size);
    return sdk_size(width, nav_more(sdk_height(list_size), sdk_height(right_size)));
}

static void paint_wide(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t list_width = panes_list_width(node, sdk_width(size));
    uint32_t border = sdk_token(sdk_token_border_width);
    uint32_t right = panes_right(node);
    uint32_t height = sdk_height(size);
    sdk_place(sdk_child(node, 0), point, sdk_size(list_width, height));
    if (sdk_child_count(node) > 1) {
        sdk_rect(sdk_point(sdk_left(point) + list_width, sdk_top(point)), sdk_size(border, height), sdk_box_divider);
    }
    if (right != sdk_node_none) {
        SdkPoint start = sdk_point(sdk_left(point) + list_width + border, sdk_top(point));
        sdk_place(sdk_child(node, right), start, sdk_size(panes_detail_width(sdk_width(size), list_width), height));
    }
}

void nav_panes_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t count = sdk_child_count(node);
    bool narrow = !panes_wide(size);
    sdk_clip(node, point, size);
    sdk_set_state(node, narrow ? panes_narrow_bit : 0);
    if (count > 0 && narrow) {
        sdk_place(sdk_child(node, panes_only(node)), point, size);
    } else if (count > 0) {
        paint_wide(node, point, size);
    }
    if (narrow && count > 1 && panes_chosen(node) && sdk_writes(node, nav_list_detail_chosen) != 0) {
        sdk_escape_target(node);
    }
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

uint32_t nav_panes_event(SdkNode node, uint32_t kind, uint32_t argument) {
    bool escape = kind == sdk_event_key && argument == sdk_key_escape;
    bool narrow = (sdk_state(node) & panes_narrow_bit) != 0;
    bool can_close = sdk_child_count(node) > 1 && panes_chosen(node) && sdk_writes(node, nav_list_detail_chosen) != 0;
    if (!escape || !narrow || !can_close) {
        return 0;
    }
    sdk_scratch_clear();
    sdk_write_text(node, nav_list_detail_chosen, sdk_ref_scratch);
    return 1;
}
