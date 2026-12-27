#include "parts.h"

static uint32_t crumb_spacer(uint32_t icon) {
    return icon + sdk_token(sdk_token_gap) * nav_halves;
}

static void crumb_separator(SdkNode node, SdkPoint origin, uint32_t line, uint32_t icon) {
    uint32_t top = sdk_top(origin) + nav_centered(line, icon);
    uint32_t left = sdk_left(origin) + sdk_token(sdk_token_gap);
    if (sdk_number(node, nav_breadcrumb_separator) == nav_breadcrumb_separator_chevron) {
        sdk_icon(sdk_point(left, top), sdk_size(icon, icon), nav_icon_chevron, sdk_style_caption);
        return;
    }
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    sdk_rect(sdk_point(left + nav_centered(icon, thin), top), sdk_size(thin, icon), sdk_box_divider);
}

static void crumb_place(SdkNode child, SdkPoint corner, SdkSize room, bool last) {
    sdk_place(child, corner, room);
    if (last) {
        sdk_a11y_child_state(child, sdk_a11y_current);
    } else {
        sdk_ink(child, sdk_style_quiet);
    }
}

static uint32_t crumb_next_slot(TrailFlow *flow, uint32_t spacer, uint32_t index) {
    return index > 0 ? nav_flow_next(flow, spacer) : 0;
}

static SdkSize crumbs_walk(SdkNode node, SdkPoint point, SdkSize size, bool paint) {
    uint32_t icon = nav_icon_side();
    uint32_t line = nav_flow_line(node, icon);
    uint32_t count = sdk_child_count(node);
    TrailFlow flow = {sdk_width(size), 0, 0, 0, 0};
    for (uint32_t i = 0; i < count; i++) {
        SdkSize measured = sdk_child_size(sdk_child(node, i));
        uint32_t mark = crumb_next_slot(&flow, crumb_spacer(icon), i);
        if (i > 0 && paint) {
            crumb_separator(node, sdk_point(sdk_left(point) + mark, sdk_top(point) + flow.line * line), line, icon);
        }
        SdkSize room = sdk_size(nav_fitted(&flow, sdk_width(measured)), sdk_height(measured));
        uint32_t left = nav_flow_next(&flow, sdk_width(room));
        if (paint) {
            SdkPoint corner = sdk_point(sdk_left(point) + left, sdk_top(point) + flow.line * line + nav_centered(line, sdk_height(room)));
            crumb_place(sdk_child(node, i), corner, room, i + 1 == count);
        }
    }
    return sdk_size(nav_fitted(&flow, flow.widest), (flow.line + 1) * line);
}

SdkSize nav_crumbs_measure(SdkNode node, SdkSize max) {
    return crumbs_walk(node, 0, max, false);
}

void nav_crumbs_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)crumbs_walk(node, point, size, true);
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

static bool steps_vertical(SdkNode node) {
    return sdk_number(node, nav_steps_direction) == nav_steps_direction_vertical;
}

static uint32_t step_joint(void) {
    return sdk_token(sdk_token_gap) * nav_halves;
}

static void step_number(uint32_t index, SdkPoint point, uint32_t side, uint32_t style) {
    SdkSize digits = sdk_value_size((int32_t)index + 1, 0, style);
    SdkPoint centre = sdk_point(sdk_left(point) + nav_centered(side, sdk_width(digits)), sdk_top(point) + nav_centered(side, sdk_height(digits)));
    sdk_value_draw((int32_t)index + 1, 0, centre, style);
}

static void step_icon(SdkPoint point, uint32_t side, uint32_t icon, uint32_t style) {
    uint32_t inner = nav_icon_side();
    uint32_t edge = nav_centered(side, inner);
    sdk_icon(sdk_point(sdk_left(point) + edge, sdk_top(point) + edge), sdk_size(inner, inner), icon, style);
}

static void say_done(SdkNode title) {
    static const char word[] = "Done";
    sdk_scratch_clear();
    for (uint32_t i = 0; i + 1 < sizeof word; i++) {
        (void)sdk_scratch_put((uint8_t)word[i]);
    }
    sdk_a11y_description(title, sdk_ref_scratch);
}

static void step_state(SdkNode title, bool here, bool failed, bool done) {
    if (here) {
        sdk_a11y_child_state(title, sdk_a11y_current | (failed ? sdk_a11y_invalid : 0));
    }
    if (done) {
        say_done(title);
    }
}

static bool step_is_done(int32_t index, int32_t current, int32_t status) {
    return index < current || (index == current && status == nav_steps_status_finish);
}

static void step_glyph(SdkPoint point, uint32_t side, uint32_t index, uint32_t flags) {
    enum { flag_here = 1, flag_done = 2, flag_failed = 4 };
    if ((flags & flag_failed) != 0) {
        step_icon(point, side, nav_icon_close, sdk_style_error);
    } else if ((flags & flag_done) != 0) {
        step_icon(point, side, nav_icon_check, sdk_style_link);
    } else {
        step_number(index, point, side, (flags & flag_here) != 0 ? sdk_style_inverse : sdk_style_placeholder);
    }
}

static void step_mark(SdkNode node, uint32_t index, SdkPoint point, uint32_t side) {
    enum { flag_here = 1, flag_done = 2, flag_failed = 4 };
    int32_t current = sdk_number(node, nav_steps_current);
    int32_t status = sdk_number(node, nav_steps_status);
    bool done = step_is_done((int32_t)index, current, status);
    bool here = (int32_t)index == current;
    bool failed = here && status == nav_steps_status_error;
    sdk_rect(point, sdk_size(side, side), here && !done && !failed ? sdk_box_button_primary : sdk_box_button);
    step_glyph(point, side, index, (here ? flag_here : 0u) | (done ? flag_done : 0u) | (failed ? flag_failed : 0u));
    step_state(sdk_child(node, index), here, failed, done);
}

static void step_paint(SdkNode node, uint32_t index, SdkPoint point, uint32_t limit) {
    SdkNode title = sdk_child(node, index);
    SdkSize measured = sdk_child_size(title);
    uint32_t side = nav_marker_side();
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t height = nav_more(side, sdk_height(measured));
    uint32_t across = limit == 0 ? height : nav_flow_line(node, side);
    step_mark(node, index, sdk_point(sdk_left(point), sdk_top(point) + nav_centered(across, side)), side);
    uint32_t lead = side + gap;
    uint32_t text = limit > lead ? nav_less(sdk_width(measured), limit - lead) : sdk_width(measured);
    sdk_place(title, sdk_point(sdk_left(point) + lead, sdk_top(point) + nav_centered(across, sdk_height(measured))), sdk_size(text, sdk_height(measured)));
}

static void step_link(SdkPoint point, uint32_t span, uint32_t side, bool vertical) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t joint = step_joint();
    if (!vertical) {
        sdk_rect(sdk_point(sdk_left(point) - joint, sdk_top(point) + nav_centered(span, thin)), sdk_size(joint, thin), sdk_box_divider);
        return;
    }
    uint32_t below = nav_centered(span, side) + side;
    sdk_rect(sdk_point(sdk_left(point) + nav_centered(side, thin), sdk_top(point) + below), sdk_size(thin, span + joint - below), sdk_box_divider);
}

static uint32_t step_flow_at(SdkNode node, TrailFlow *flow, uint32_t index, uint32_t *width) {
    *width = nav_fitted(flow, nav_step_width(sdk_child_size(sdk_child(node, index))));
    return nav_flow_next(flow, *width);
}

static SdkSize steps_flow_walk(SdkNode node, SdkPoint point, SdkSize size, bool paint) {
    uint32_t side = nav_marker_side();
    uint32_t joint = step_joint();
    uint32_t line = nav_flow_line(node, side);
    uint32_t count = sdk_child_count(node);
    TrailFlow flow = {sdk_width(size), joint, 0, 0, 0};
    for (uint32_t i = 0; i < count; i++) {
        uint32_t width = 0;
        uint32_t left = step_flow_at(node, &flow, i, &width);
        if (paint) {
            SdkPoint corner = sdk_point(sdk_left(point) + left, sdk_top(point) + flow.line * (line + joint));
            step_paint(node, i, corner, width);
            if (left > 0) {
                step_link(corner, line, side, false);
            }
        }
    }
    return sdk_size(flow.widest, (flow.line + 1) * line + flow.line * joint);
}

static SdkSize steps_stack_walk(SdkNode node, SdkPoint point, bool paint) {
    uint32_t side = nav_marker_side();
    uint32_t joint = step_joint();
    uint32_t along = 0;
    uint32_t across = side;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize title = sdk_child_size(sdk_child(node, i));
        uint32_t extent = nav_more(side, sdk_height(title));
        across = nav_more(across, nav_step_width(title));
        if (paint) {
            SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + along);
            step_paint(node, i, corner, 0);
            if (i + 1 < sdk_child_count(node)) {
                step_link(corner, extent, side, true);
            }
        }
        along += extent + joint;
    }
    return sdk_size(across, nav_minus(along, joint));
}

static SdkSize steps_walk(SdkNode node, SdkPoint point, SdkSize size, bool paint) {
    return steps_vertical(node) ? steps_stack_walk(node, point, paint) : steps_flow_walk(node, point, size, paint);
}

SdkSize nav_steps_measure(SdkNode node, SdkSize max) {
    return steps_walk(node, 0, max, false);
}

void nav_steps_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)steps_walk(node, point, size, true);
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
    sdk_a11y_state(node, sdk_a11y_positioned, sdk_slot_count);
}
