#include "parts.h"

static uint32_t crumb_spacer(void) {
    return nav_icon_side() + sdk_token(sdk_token_gap) * nav_halves;
}

SdkSize nav_crumbs_measure(SdkNode node, SdkSize max) {
    TrailFlow flow = {sdk_width(max), 0, 0, 0, 0};
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (i > 0) {
            (void)nav_flow_next(&flow, crumb_spacer());
        }
        (void)nav_flow_next(&flow, nav_fitted(&flow, sdk_width(sdk_child_size(sdk_child(node, i)))));
    }
    return sdk_size(nav_fitted(&flow, flow.widest), (flow.line + 1) * nav_flow_line(node, nav_icon_side()));
}

static void crumb_separator(SdkNode node, uint32_t left, uint32_t top, uint32_t height) {
    uint32_t mark = nav_icon_side();
    uint32_t gap = sdk_token(sdk_token_gap);
    if (sdk_number(node, nav_breadcrumb_separator) == nav_breadcrumb_separator_chevron) {
        sdk_icon(sdk_point(left + gap, top + nav_centered(height, mark)), sdk_size(mark, mark), nav_icon_chevron, sdk_style_caption);
        return;
    }
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    sdk_rect(sdk_point(left + gap + nav_centered(mark, thin), top + nav_centered(height, mark)), sdk_size(thin, mark), sdk_box_divider);
}

static void crumb_level(SdkNode child, bool last) {
    if (last) {
        sdk_a11y_child_state(child, sdk_a11y_current);
    } else {
        sdk_ink(child, sdk_style_quiet);
    }
}

void nav_crumbs_paint(SdkNode node, SdkPoint point, SdkSize size) {
    TrailFlow flow = {sdk_width(size), 0, 0, 0, 0};
    uint32_t line = nav_flow_line(node, nav_icon_side());
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize measured = sdk_child_size(child);
        if (i > 0) {
            uint32_t mark = nav_flow_next(&flow, crumb_spacer());
            crumb_separator(node, sdk_left(point) + mark, sdk_top(point) + flow.line * line, line);
        }
        SdkSize room = sdk_size(nav_fitted(&flow, sdk_width(measured)), sdk_height(measured));
        uint32_t left = sdk_left(point) + nav_flow_next(&flow, sdk_width(room));
        SdkPoint corner = sdk_point(left, sdk_top(point) + flow.line * line + nav_centered(line, sdk_height(room)));
        sdk_place(child, corner, room);
        crumb_level(child, i + 1 == sdk_child_count(node));
    }
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

static bool steps_vertical(SdkNode node) {
    return sdk_number(node, nav_steps_direction) == nav_steps_direction_vertical;
}

static uint32_t step_joint(void) {
    return sdk_token(sdk_token_gap) * nav_halves;
}

static uint32_t step_line(SdkNode node) {
    return nav_flow_line(node, nav_marker_side());
}

SdkSize nav_steps_measure(SdkNode node, SdkSize max) {
    uint32_t along = 0;
    uint32_t across = nav_marker_side();
    if (!steps_vertical(node)) {
        TrailFlow flow = {sdk_width(max), step_joint(), 0, 0, 0};
        for (uint32_t i = 0; i < sdk_child_count(node); i++) {
            (void)nav_flow_next(&flow, nav_fitted(&flow, nav_step_width(sdk_child_size(sdk_child(node, i)))));
        }
        return sdk_size(flow.widest, (flow.line + 1) * step_line(node) + flow.line * step_joint());
    }
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize title = sdk_child_size(sdk_child(node, i));
        along += nav_more(nav_marker_side(), sdk_height(title)) + step_joint();
        across = nav_more(across, nav_step_width(title));
    }
    return sdk_size(across, nav_minus(along, step_joint()));
}

static void step_number(uint32_t index, SdkPoint point, uint32_t style) {
    uint32_t side = nav_marker_side();
    SdkSize digits = sdk_value_size((int32_t)index + 1, 0, style);
    SdkPoint centre = sdk_point(sdk_left(point) + nav_centered(side, sdk_width(digits)), sdk_top(point) + nav_centered(side, sdk_height(digits)));
    sdk_value_draw((int32_t)index + 1, 0, centre, style);
}

static void step_icon(SdkPoint point, uint32_t icon, uint32_t style) {
    uint32_t side = nav_marker_side();
    uint32_t inner = nav_icon_side();
    sdk_icon(sdk_point(sdk_left(point) + nav_centered(side, inner), sdk_top(point) + nav_centered(side, inner)), sdk_size(inner, inner), icon, style);
}

static bool step_done(SdkNode node, uint32_t index) {
    int32_t current = sdk_number(node, nav_steps_current);
    return (int32_t)index < current || ((int32_t)index == current && sdk_number(node, nav_steps_status) == nav_steps_status_finish);
}

static void step_mark(SdkNode node, uint32_t index, SdkPoint point) {
    int32_t current = sdk_number(node, nav_steps_current);
    int32_t status = sdk_number(node, nav_steps_status);
    uint32_t side = nav_marker_side();
    bool done = step_done(node, index);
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

static void say_done(SdkNode title) {
    static const char word[] = "Done";
    sdk_scratch_clear();
    for (uint32_t i = 0; i + 1 < sizeof word; i++) {
        (void)sdk_scratch_put((uint8_t)word[i]);
    }
    sdk_a11y_description(title, sdk_ref_scratch);
}

static void step_state(SdkNode node, uint32_t index) {
    int32_t current = sdk_number(node, nav_steps_current);
    bool failed = sdk_number(node, nav_steps_status) == nav_steps_status_error;
    if ((int32_t)index == current) {
        sdk_a11y_child_state(sdk_child(node, index), sdk_a11y_current | (failed ? sdk_a11y_invalid : 0));
    }
    if (step_done(node, index)) {
        say_done(sdk_child(node, index));
    }
}

static uint32_t step_paint(SdkNode node, uint32_t index, SdkPoint point, uint32_t limit) {
    SdkNode title = sdk_child(node, index);
    SdkSize measured = sdk_child_size(title);
    uint32_t mark = nav_marker_side();
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t height = nav_more(mark, sdk_height(measured));
    uint32_t across = steps_vertical(node) ? height : step_line(node);
    uint32_t top = sdk_top(point) + nav_centered(across, mark);
    step_mark(node, index, sdk_point(sdk_left(point), top));
    step_state(node, index);
    uint32_t text_top = sdk_top(point) + nav_centered(across, sdk_height(measured));
    uint32_t text = limit > mark + gap ? nav_less(sdk_width(measured), limit - mark - gap) : sdk_width(measured);
    sdk_place(title, sdk_point(sdk_left(point) + mark + gap, text_top), sdk_size(text, sdk_height(measured)));
    return height;
}

static void step_connector(SdkPoint point, uint32_t line) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    SdkPoint start = sdk_point(sdk_left(point) - step_joint(), sdk_top(point) + nav_centered(line, thin));
    sdk_rect(start, sdk_size(step_joint(), thin), sdk_box_divider);
}

static void step_riser(SdkPoint point, uint32_t extent) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t side = nav_marker_side();
    uint32_t below = nav_centered(extent, side) + side;
    SdkPoint start = sdk_point(sdk_left(point) + nav_centered(side, thin), sdk_top(point) + below);
    sdk_rect(start, sdk_size(thin, extent + step_joint() - below), sdk_box_divider);
}

static void steps_flow_paint(SdkNode node, SdkPoint point, SdkSize size) {
    TrailFlow flow = {sdk_width(size), step_joint(), 0, 0, 0};
    uint32_t line = step_line(node);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        uint32_t width = nav_fitted(&flow, nav_step_width(sdk_child_size(sdk_child(node, i))));
        uint32_t left = nav_flow_next(&flow, width);
        SdkPoint corner = sdk_point(sdk_left(point) + left, sdk_top(point) + flow.line * (line + step_joint()));
        (void)step_paint(node, i, corner, width);
        if (left > 0) {
            step_connector(corner, line);
        }
    }
}

static void steps_stack_paint(SdkNode node, SdkPoint point) {
    uint32_t top = sdk_top(point);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkPoint corner = sdk_point(sdk_left(point), top);
        uint32_t extent = step_paint(node, i, corner, 0);
        if (i + 1 < sdk_child_count(node)) {
            step_riser(corner, extent);
        }
        top += extent + step_joint();
    }
}

void nav_steps_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!steps_vertical(node)) {
        steps_flow_paint(node, point, size);
    } else {
        steps_stack_paint(node, point);
    }
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
    sdk_a11y_state(node, sdk_a11y_positioned, sdk_slot_count);
}
