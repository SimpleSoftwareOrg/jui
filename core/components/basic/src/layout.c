#include "parts.h"

static uint32_t stack_word(uint32_t axis, uint32_t justify, uint32_t align) {
    return axis << sdk_stack_axis_shift | (justify & sdk_stack_field_mask) << sdk_stack_justify_shift |
           (align & sdk_stack_field_mask) << sdk_stack_align_shift | sdk_token_gap << sdk_stack_gap_shift;
}

static uint32_t enum_slot(SdkNode node, uint32_t slot, uint32_t fallback) {
    int32_t value = sdk_number(node, slot);
    uint32_t result = fallback;
    int32_t probe = 1;
    for (uint32_t i = 0; i < sdk_stack_field_mask; i++) {
        result = probe == value ? i : result;
        probe++;
    }
    return result;
}

static uint32_t row_layout(SdkNode node) {
    return stack_word(sdk_axis_horizontal, enum_slot(node, jui_basic_stack_justify, sdk_justify_start),
                      enum_slot(node, jui_basic_stack_align, sdk_align_stretch));
}

static uint32_t column_layout(SdkNode node) {
    return stack_word(sdk_axis_vertical, enum_slot(node, jui_basic_stack_justify, sdk_justify_start),
                      enum_slot(node, jui_basic_stack_align, sdk_align_stretch));
}

static uint32_t list_axis(SdkNode node) {
    return enum_slot(node, jui_basic_list_direction, 0) == 0 ? sdk_axis_vertical : sdk_axis_horizontal;
}

static uint32_t list_layout(SdkNode node) {
    return stack_word(list_axis(node), sdk_justify_start, enum_slot(node, jui_basic_list_align, sdk_align_stretch));
}

SdkSize basic_row_measure(SdkNode node, SdkSize max) {
    return sdk_stack_measure(node, max, row_layout(node));
}

void basic_row_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_stack_place(node, point, size, row_layout(node));
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

SdkSize basic_column_measure(SdkNode node, SdkSize max) {
    return sdk_stack_measure(node, max, column_layout(node));
}

void basic_column_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_stack_place(node, point, size, column_layout(node));
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

void basic_list_constrain(SdkNode node, SdkSize max) {
    uint32_t axis = list_axis(node);
    SdkSize unbounded = axis == sdk_axis_vertical ? sdk_size(sdk_width(max), sdk_pack_mask) : sdk_size(sdk_pack_mask, sdk_height(max));
    sdk_scroller(node, axis);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_constrain(sdk_child(node, i), unbounded);
    }
}

SdkSize basic_list_measure(SdkNode node, SdkSize max) {
    return sdk_stack_measure(node, max, list_layout(node));
}

void basic_list_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_clip(node, point, sdk_child_size(node));
    sdk_stack_place(node, point, size, list_layout(node));
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
}

static uint32_t inset_extent(uint32_t extent, uint32_t padding) {
    if (extent >= sdk_pack_mask) {
        return extent;
    }
    return extent > padding + padding ? extent - padding - padding : 0;
}

static uint32_t inset(SdkSize max, uint32_t padding) {
    return sdk_size(inset_extent(sdk_width(max), padding), inset_extent(sdk_height(max), padding));
}

void basic_card_constrain(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) > 0) {
        sdk_constrain(sdk_child(node, 0), inset(max, sdk_token(sdk_token_card_padding)));
    }
}

SdkSize basic_card_measure(SdkNode node, SdkSize max) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    SdkSize child = sdk_child_count(node) > 0 ? sdk_child_size(sdk_child(node, 0)) : 0;
    (void)max;
    return sdk_size(sdk_width(child) + padding + padding, sdk_height(child) + padding + padding);
}

void basic_card_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    if (!basic_in_dialog(node)) {
        sdk_rect(point, sdk_child_size(node), sdk_box_card);
    }
    if (sdk_child_count(node) > 0) {
        SdkNode child = sdk_child(node, 0);
        sdk_place(child, sdk_point(sdk_left(point) + padding, sdk_top(point) + padding), inset(size, padding));
    }
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

SdkSize basic_divider_measure(SdkNode node, SdkSize max) {
    uint32_t thickness = sdk_token(sdk_token_divider_thickness);
    uint32_t gap = sdk_token(sdk_token_gap);
    if (sdk_number(node, jui_basic_divider_axis) == jui_basic_divider_vertical) {
        return sdk_size(thickness + gap + gap, sdk_token(sdk_token_line_height_body));
    }
    return sdk_size(sdk_width(max) < sdk_pack_mask ? sdk_width(max) : 0, thickness + gap + gap);
}

void basic_divider_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t thickness = sdk_token(sdk_token_divider_thickness);
    uint32_t gap = sdk_token(sdk_token_gap);
    if (sdk_number(node, jui_basic_divider_axis) == jui_basic_divider_vertical) {
        sdk_rect(sdk_point(sdk_left(point) + gap, sdk_top(point)), sdk_size(thickness, sdk_height(size)), sdk_box_divider);
    } else {
        sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + gap), sdk_size(sdk_width(size), thickness), sdk_box_divider);
    }
    sdk_a11y(node, sdk_role_separator, sdk_slot_count);
}
