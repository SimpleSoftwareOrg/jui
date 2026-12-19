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
        left += sdk_width(measured);
    }
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

static bool steps_vertical(SdkNode node) {
    return sdk_number(node, nav_steps_direction) == nav_steps_direction_vertical;
}

static uint32_t step_width(SdkSize title) {
    return mark_size() + sdk_token(sdk_token_gap) + sdk_width(title);
}

SdkSize nav_steps_measure(SdkNode node, SdkSize max) {
    bool vertical = steps_vertical(node);
    uint32_t joint = sdk_token(sdk_token_gap) * nav_halves;
    uint32_t along = 0;
    uint32_t across = mark_size();
    (void)max;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize title = sdk_child_size(sdk_child(node, i));
        uint32_t extent = vertical ? nav_more(mark_size(), sdk_height(title)) : step_width(title);
        along += extent + (i > 0 ? joint : 0);
        across = nav_more(across, vertical ? step_width(title) : sdk_height(title));
    }
    return vertical ? sdk_size(across, along) : sdk_size(along, across);
}

static void step_mark(SdkNode node, uint32_t index, SdkPoint point) {
    int32_t current = sdk_number(node, nav_steps_current);
    int32_t status = sdk_number(node, nav_steps_status);
    uint32_t mark = mark_size();
    bool done = (int32_t)index < current;
    bool here = (int32_t)index == current;
    bool failed = here && status == nav_steps_status_error;
    sdk_rect(point, sdk_size(mark, mark), (done || here) && !failed ? sdk_box_check_on : sdk_box_check_off);
    if (failed) {
        sdk_icon(point, sdk_size(mark, mark), nav_icon_close, sdk_style_error);
    } else if (done || (here && status == nav_steps_status_finish)) {
        sdk_icon(point, sdk_size(mark, mark), nav_icon_check, sdk_style_inverse);
    }
}

static uint32_t step_paint(SdkNode node, uint32_t index, SdkPoint point, uint32_t across) {
    SdkNode title = sdk_child(node, index);
    SdkSize measured = sdk_child_size(title);
    uint32_t mark = mark_size();
    uint32_t height = nav_more(mark, sdk_height(measured));
    uint32_t top = sdk_top(point) + nav_centered(steps_vertical(node) ? height : across, mark);
    step_mark(node, index, sdk_point(sdk_left(point), top));
    uint32_t text_top = sdk_top(point) + nav_centered(steps_vertical(node) ? height : across, sdk_height(measured));
    sdk_place(title, sdk_point(sdk_left(point) + mark + sdk_token(sdk_token_gap), text_top), measured);
    return steps_vertical(node) ? height : step_width(measured);
}

void nav_steps_paint(SdkNode node, SdkPoint point, SdkSize size) {
    bool vertical = steps_vertical(node);
    uint32_t joint = sdk_token(sdk_token_gap) * nav_halves;
    uint32_t left = sdk_left(point);
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        uint32_t extent = step_paint(node, i, sdk_point(left, top), sdk_height(size)) + joint;
        left += vertical ? 0 : extent;
        top += vertical ? extent : 0;
    }
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
}
