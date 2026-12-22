#include "parts.h"

static uint32_t mark_size(void) {
    return sdk_token(sdk_token_icon_size);
}

static uint32_t crumb_spacer(void) {
    return mark_size() + sdk_token(sdk_token_gap) * nav_halves;
}

typedef struct {
    uint32_t room;
    uint32_t joint;
    uint32_t across;
    uint32_t line;
    uint32_t widest;
} TrailFlow;

static uint32_t flow_line(SdkNode node, uint32_t height) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height = nav_more(height, sdk_height(sdk_child_size(sdk_child(node, i))));
    }
    return height;
}

static uint32_t fitted(const TrailFlow *flow, uint32_t width) {
    return flow->room > 0 && width > flow->room ? flow->room : width;
}

static uint32_t flow_next(TrailFlow *flow, uint32_t width) {
    if (flow->across > 0 && flow->room > 0 && flow->across + width > flow->room) {
        flow->line++;
        flow->across = 0;
    }
    uint32_t left = flow->across;
    flow->across = left + width + flow->joint;
    flow->widest = nav_more(flow->widest, left + width);
    return left;
}

SdkSize nav_crumbs_measure(SdkNode node, SdkSize max) {
    TrailFlow flow = {sdk_width(max), 0, 0, 0, 0};
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (i > 0) {
            (void)flow_next(&flow, crumb_spacer());
        }
        (void)flow_next(&flow, fitted(&flow, sdk_width(sdk_child_size(sdk_child(node, i)))));
    }
    return sdk_size(fitted(&flow, flow.widest), (flow.line + 1) * flow_line(node, mark_size()));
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
    TrailFlow flow = {sdk_width(size), 0, 0, 0, 0};
    uint32_t line = flow_line(node, mark_size());
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize measured = sdk_child_size(child);
        if (i > 0) {
            uint32_t mark = flow_next(&flow, crumb_spacer());
            crumb_separator(node, sdk_left(point) + mark, sdk_top(point) + flow.line * line, line);
        }
        uint32_t width = fitted(&flow, sdk_width(measured));
        uint32_t left = sdk_left(point) + flow_next(&flow, width);
        uint32_t top = sdk_top(point) + flow.line * line + nav_centered(line, sdk_height(measured));
        sdk_place(child, sdk_point(left, top), sdk_size(width, sdk_height(measured)));
    }
    sdk_a11y(node, sdk_role_navigation, sdk_slot_count);
}

static bool steps_vertical(SdkNode node) {
    return sdk_number(node, nav_steps_direction) == nav_steps_direction_vertical;
}

static uint32_t step_width(SdkSize title) {
    return mark_size() + sdk_token(sdk_token_gap) + sdk_width(title);
}

static uint32_t step_joint(void) {
    return sdk_token(sdk_token_gap) * nav_halves;
}

static uint32_t step_line(SdkNode node) {
    return flow_line(node, mark_size());
}

SdkSize nav_steps_measure(SdkNode node, SdkSize max) {
    uint32_t along = 0;
    uint32_t across = mark_size();
    if (!steps_vertical(node)) {
        TrailFlow flow = {sdk_width(max), step_joint(), 0, 0, 0};
        for (uint32_t i = 0; i < sdk_child_count(node); i++) {
            (void)flow_next(&flow, fitted(&flow, step_width(sdk_child_size(sdk_child(node, i)))));
        }
        return sdk_size(flow.widest, (flow.line + 1) * step_line(node) + flow.line * step_joint());
    }
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize title = sdk_child_size(sdk_child(node, i));
        along += nav_more(mark_size(), sdk_height(title)) + (i > 0 ? step_joint() : 0);
        across = nav_more(across, step_width(title));
    }
    return sdk_size(across, along);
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

static uint32_t step_paint(SdkNode node, uint32_t index, SdkPoint point, uint32_t limit) {
    SdkNode title = sdk_child(node, index);
    SdkSize measured = sdk_child_size(title);
    uint32_t mark = mark_size();
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t height = nav_more(mark, sdk_height(measured));
    uint32_t across = steps_vertical(node) ? height : step_line(node);
    uint32_t top = sdk_top(point) + nav_centered(across, mark);
    step_mark(node, index, sdk_point(sdk_left(point), top));
    uint32_t text_top = sdk_top(point) + nav_centered(across, sdk_height(measured));
    uint32_t text = limit > mark + gap ? nav_less(sdk_width(measured), limit - mark - gap) : sdk_width(measured);
    sdk_place(title, sdk_point(sdk_left(point) + mark + gap, text_top), sdk_size(text, sdk_height(measured)));
    return height;
}

static void steps_flow_paint(SdkNode node, SdkPoint point, SdkSize size) {
    TrailFlow flow = {sdk_width(size), step_joint(), 0, 0, 0};
    uint32_t line = step_line(node);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        uint32_t width = fitted(&flow, step_width(sdk_child_size(sdk_child(node, i))));
        uint32_t left = flow_next(&flow, width);
        uint32_t top = flow.line * (line + step_joint());
        (void)step_paint(node, i, sdk_point(sdk_left(point) + left, sdk_top(point) + top), width);
    }
}

void nav_steps_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (!steps_vertical(node)) {
        steps_flow_paint(node, point, size);
    } else {
        uint32_t top = sdk_top(point);
        for (uint32_t i = 0; i < sdk_child_count(node); i++) {
            top += step_paint(node, i, sdk_point(sdk_left(point), top), 0) + step_joint();
        }
    }
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
}
