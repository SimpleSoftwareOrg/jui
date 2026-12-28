#include "parts.h"

static uint32_t stack_word(uint32_t axis, uint32_t justify, uint32_t align, uint32_t gap) {
    return axis << sdk_stack_axis_shift | (justify & sdk_stack_field_mask) << sdk_stack_justify_shift |
           (align & sdk_stack_field_mask) << sdk_stack_align_shift | gap << sdk_stack_gap_shift;
}

static uint32_t enum_slot(SdkNode node, uint32_t slot, uint32_t fallback) {
    int32_t value = sdk_number(node, slot);
    return value > 0 && value <= sdk_stack_field_mask ? (uint32_t)value - 1 : fallback;
}

static uint32_t line_layout(SdkNode node, uint32_t axis) {
    bool close = axis == sdk_axis_vertical && basic_in_row(node);
    return stack_word(axis, enum_slot(node, jui_basic_stack_justify, sdk_justify_start), enum_slot(node, jui_basic_stack_align, sdk_align_stretch),
                      close ? sdk_token_focus_width : sdk_token_gap);
}

static uint32_t list_axis(SdkNode node) {
    return enum_slot(node, jui_basic_list_direction, 0) == 0 ? sdk_axis_vertical : sdk_axis_horizontal;
}

static uint32_t list_layout(SdkNode node) {
    return stack_word(list_axis(node), sdk_justify_start, enum_slot(node, jui_basic_list_align, sdk_align_stretch), sdk_token_gap);
}

SdkSize basic_row_measure(SdkNode node, SdkSize max) {
    return sdk_stack_measure(node, max, line_layout(node, sdk_axis_horizontal));
}

void basic_row_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_stack_place(node, point, size, line_layout(node, sdk_axis_horizontal));
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

SdkSize basic_column_measure(SdkNode node, SdkSize max) {
    return basic_has_rows(node) ? basic_rows_walk(node, 0, max, false) : sdk_stack_measure(node, max, line_layout(node, sdk_axis_vertical));
}

void basic_column_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (basic_has_rows(node)) {
        (void)basic_rows_walk(node, point, size, true);
    } else {
        sdk_stack_place(node, point, size, line_layout(node, sdk_axis_vertical));
    }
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
    return basic_has_rows(node) ? basic_rows_walk(node, 0, max, false) : sdk_stack_measure(node, max, list_layout(node));
}

void basic_list_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_clip(node, point, sdk_child_size(node));
    if (basic_has_rows(node)) {
        (void)basic_rows_walk(node, point, size, true);
    } else {
        sdk_stack_place(node, point, size, list_layout(node));
    }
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

static bool card_warning(SdkNode node) {
    return basic_listed(node, jui_basic_card_tone, jui_basic_tone_values, jui_basic_tone_count) == sdk_tone_warning;
}

void basic_card_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_card_padding);
    uint32_t box = card_warning(node) ? sdk_box_card_warning : sdk_box_card;
    if (!basic_in_dialog(node)) {
        sdk_rect(point, sdk_child_size(node), box);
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

uint32_t basic_date_shape(SdkNode node) {
    uint32_t day = sdk_number(node, jui_basic_date_enable_date) != 0 ? 1 : 0;
    uint32_t clock = sdk_number(node, jui_basic_date_enable_time) != 0 ? 1 : 0;
    return day | clock << 1;
}
