#include "parts.h"

uint32_t nav_flow_line(SdkNode node, uint32_t height) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height = nav_more(height, sdk_height(sdk_child_size(sdk_child(node, i))));
    }
    return height;
}

uint32_t nav_fitted(const TrailFlow *flow, uint32_t width) {
    return flow->room > 0 && width > flow->room ? flow->room : width;
}

uint32_t nav_flow_next(TrailFlow *flow, uint32_t width) {
    if (flow->across > 0 && flow->room > 0 && flow->across + width > flow->room) {
        flow->line++;
        flow->across = 0;
    }
    uint32_t left = flow->across;
    flow->across = left + width + flow->joint;
    flow->widest = nav_more(flow->widest, left + width);
    return left;
}

uint32_t nav_icon_side(void) {
    uint32_t grown = sdk_token(sdk_token_font_size_caption) * nav_icon_letters / nav_icon_parts;
    return nav_more(grown / nav_icon_step * nav_icon_step, sdk_token(sdk_token_icon_size));
}

uint32_t nav_marker_side(void) {
    return sdk_height(sdk_value_size(0, 0, sdk_style_body)) + sdk_token(sdk_token_gap);
}

uint32_t nav_step_width(SdkSize title) {
    return nav_marker_side() + sdk_token(sdk_token_gap) + sdk_width(title);
}
