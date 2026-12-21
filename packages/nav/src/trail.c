#include "parts.h"

static uint32_t mark_size(void) {
    return sdk_token(sdk_token_icon_size);
}

static uint32_t crumb_spacer(void) {
    return mark_size() + sdk_token(sdk_token_gap) * nav_halves;
}

SdkSize nav_crumbs_measure(SdkNode node, SdkSize max) {
    uint32_t width = 0;
    uint32_t height = mark_size();
    (void)max;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize child = sdk_child_size(sdk_child(node, i));
        width += sdk_width(child) + (i > 0 ? crumb_spacer() : 0);
        height = nav_more(height, sdk_height(child));
    }
    return sdk_size(width, height);
}

static void crumb_separator(SdkNode node, uint32_t left, uint32_t top, uint32_t height) {
    uint32_t mark = mark_size();
    uint32_t gap = sdk_token(sdk_token_gap);
    if (sdk_number(node, nav_breadcrumb_separator) == nav_breadcrumb_separator_chevron) {
        sdk_icon(sdk_point(left + gap, top + nav_centered(height, mark)), sdk_size(mark, mark), nav_icon_chevron, sdk_style_caption);
        return;
    }
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    sdk_rect(sdk_point(left + gap + nav_centered(mark, thin), top + nav_centered(height, mark)), sdk_size(thin, mark), sdk_box_divider);
}

static void crumb_level(SdkNode child, bool last, SdkPoint point) {
    if (last) {
        sdk_a11y_child_state(child, sdk_a11y_current);
        return;
    }
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    SdkSize size = sdk_child_size(child);
    sdk_rect(sdk_point(sdk_left(point), sdk_top(point) + sdk_height(size) - thin), sdk_size(sdk_width(size), thin), sdk_box_divider);
}

void nav_crumbs_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize measured = sdk_child_size(child);
        if (i > 0) {
            crumb_separator(node, left, top, sdk_height(size));
            left += crumb_spacer();
        }
        sdk_place(child, sdk_point(left, top + nav_centered(sdk_height(size), sdk_height(measured))), measured);
        crumb_level(child, i + 1 == sdk_child_count(node), sdk_point(left, top + nav_centered(sdk_height(size), sdk_height(measured))));
        left += sdk_width(measured);
    }
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

static bool steps_vertical(SdkNode node) {
    return sdk_number(node, nav_steps_direction) == nav_steps_direction_vertical;
}

static uint32_t marker_side(void);

static uint32_t step_width(SdkSize title) {
    return marker_side() + sdk_token(sdk_token_gap) + sdk_width(title);
}

SdkSize nav_steps_measure(SdkNode node, SdkSize max) {
    bool vertical = steps_vertical(node);
    uint32_t joint = sdk_token(sdk_token_gap) * nav_halves;
    uint32_t along = 0;
    uint32_t across = marker_side();
    (void)max;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize title = sdk_child_size(sdk_child(node, i));
        uint32_t extent = vertical ? nav_more(marker_side(), sdk_height(title)) : step_width(title);
        along += extent + (i > 0 ? joint : 0);
        across = nav_more(across, vertical ? step_width(title) : sdk_height(title));
    }
    return vertical ? sdk_size(across, along) : sdk_size(along, across);
}

static uint32_t marker_side(void) {
    return nav_more(mark_size(), sdk_height(sdk_value_size(0, 0, sdk_style_body)) + sdk_token(sdk_token_gap));
}

static void step_number(uint32_t index, SdkPoint point, uint32_t style) {
    uint32_t side = marker_side();
    SdkSize digits = sdk_value_size((int32_t)index + 1, 0, style);
    SdkPoint centre = sdk_point(sdk_left(point) + nav_centered(side, sdk_width(digits)), sdk_top(point) + nav_centered(side, sdk_height(digits)));
    sdk_value_draw((int32_t)index + 1, 0, centre, style);
}

static void step_icon(SdkPoint point, uint32_t icon, uint32_t style) {
    uint32_t side = marker_side();
    uint32_t inner = mark_size();
    sdk_icon(sdk_point(sdk_left(point) + nav_centered(side, inner), sdk_top(point) + nav_centered(side, inner)), sdk_size(inner, inner), icon, style);
}

static void step_mark(SdkNode node, uint32_t index, SdkPoint point) {
    int32_t current = sdk_number(node, nav_steps_current);
    int32_t status = sdk_number(node, nav_steps_status);
    uint32_t side = marker_side();
    bool done = (int32_t)index < current || ((int32_t)index == current && status == nav_steps_status_finish);
    bool here = (int32_t)index == current && !done;
    bool failed = here && status == nav_steps_status_error;
    sdk_rect(point, sdk_size(side, side), here && !failed ? sdk_box_button_primary : sdk_box_button);
    if (failed) {
        step_icon(point, nav_icon_close, sdk_style_error);
    } else if (done) {
        step_icon(point, nav_icon_check, sdk_style_link);
    } else {
        step_number(index, point, here ? sdk_style_inverse : sdk_style_placeholder);
    }
}

static void step_state(SdkNode node, uint32_t index) {
    int32_t current = sdk_number(node, nav_steps_current);
    bool failed = sdk_number(node, nav_steps_status) == nav_steps_status_error;
    if ((int32_t)index == current) {
        sdk_a11y_child_state(sdk_child(node, index), sdk_a11y_current | (failed ? sdk_a11y_invalid : 0));
    }
}

static uint32_t step_paint(SdkNode node, uint32_t index, SdkPoint point, uint32_t across) {
    SdkNode title = sdk_child(node, index);
    SdkSize measured = sdk_child_size(title);
    uint32_t mark = marker_side();
    uint32_t height = nav_more(mark, sdk_height(measured));
    uint32_t top = sdk_top(point) + nav_centered(steps_vertical(node) ? height : across, mark);
    step_mark(node, index, sdk_point(sdk_left(point), top));
    step_state(node, index);
    uint32_t text_top = sdk_top(point) + nav_centered(steps_vertical(node) ? height : across, sdk_height(measured));
    sdk_place(title, sdk_point(sdk_left(point) + mark + sdk_token(sdk_token_gap), text_top), measured);
    return steps_vertical(node) ? height : mark + sdk_token(sdk_token_gap) + sdk_width(measured);
}

static void step_connector(SdkNode node, SdkPoint point, uint32_t extent, uint32_t across) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t joint = sdk_token(sdk_token_gap) * nav_halves;
    uint32_t side = marker_side();
    if (steps_vertical(node)) {
        uint32_t below = nav_centered(extent, side) + side;
        sdk_rect(sdk_point(sdk_left(point) + nav_centered(side, thin), sdk_top(point) + below), sdk_size(thin, extent + joint - below), sdk_box_divider);
        return;
    }
    sdk_rect(sdk_point(sdk_left(point) + extent, sdk_top(point) + nav_centered(across, thin)), sdk_size(joint, thin), sdk_box_divider);
}

void nav_steps_paint(SdkNode node, SdkPoint point, SdkSize size) {
    bool vertical = steps_vertical(node);
    uint32_t joint = sdk_token(sdk_token_gap) * nav_halves;
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        uint32_t extent = step_paint(node, i, sdk_point(left, top), sdk_height(size));
        if (i + 1 < sdk_child_count(node)) {
            step_connector(node, sdk_point(left, top), extent, sdk_height(size));
        }
        left += vertical ? 0 : extent + joint;
        top += vertical ? extent + joint : 0;
    }
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
}
