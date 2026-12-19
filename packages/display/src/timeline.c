#include "parts.h"

enum {
    timeline_width = 320,
    rail_width = 32
};

SdkSize display_timeline_measure(SdkNode node, SdkSize max) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height += sdk_height(sdk_child_size(sdk_child(node, i)));
    }
    return sdk_size(display_fill(max, timeline_width), height);
}

static uint32_t place_item(SdkNode node, uint32_t index, SdkPoint point, uint32_t width) {
    uint32_t count = sdk_child_count(node);
    bool reverse = sdk_number(node, display_timeline_reverse) != 0;
    SdkNode item = sdk_child(node, reverse ? count - 1 - index : index);
    uint32_t height = sdk_height(sdk_child_size(item));
    sdk_place(item, point, sdk_size(width, height));
    return height;
}

void display_timeline_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t rail = sdk_left(point) + display_centered(rail_width, thin);
    uint32_t dot = sdk_token(sdk_token_line_height_body) / display_halves;
    uint32_t top = sdk_top(point);
    uint32_t end = sdk_height(size) > dot ? sdk_height(size) - dot : 0;
    sdk_rect(sdk_point(rail, sdk_top(point) + dot), sdk_size(thin, end), sdk_box_divider);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        top += place_item(node, i, sdk_point(sdk_left(point), top), sdk_width(size));
    }
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
}

static uint32_t content_height(SdkNode node) {
    uint32_t caption = sdk_text_length(node, display_timeline_item_time) > 0 ? sdk_token(sdk_token_line_height_caption) : 0;
    uint32_t body = sdk_child_count(node) > 0 ? sdk_height(sdk_child_size(sdk_child(node, 0))) : 0;
    return caption + sdk_token(sdk_token_line_height_body) + body + sdk_token(sdk_token_padding);
}

SdkSize display_event_measure(SdkNode node, SdkSize max) {
    return sdk_size(display_fill(max, timeline_width), content_height(node));
}

static void paint_dot(SdkNode node, SdkPoint point) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    SdkPoint corner = sdk_point(sdk_left(point) + display_centered(rail_width, icon), sdk_top(point) + display_centered(line, icon));
    switch (sdk_number(node, display_timeline_item_variant)) {
    case display_timeline_item_variant_success: sdk_icon(corner, sdk_size(icon, icon), display_icon_check, sdk_style_body); return;
    case display_timeline_item_variant_warning: sdk_icon(corner, sdk_size(icon, icon), display_icon_warning, sdk_style_body); return;
    case display_timeline_item_variant_error: sdk_icon(corner, sdk_size(icon, icon), display_icon_error, sdk_style_body); return;
    default: break;
    }
    SdkPoint middle = sdk_point(sdk_left(point) + display_centered(rail_width, display_dot), sdk_top(point) + display_centered(line, display_dot));
    sdk_rect(middle, sdk_size(display_dot, display_dot), sdk_box_check_on);
}

void display_event_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t left = sdk_left(point) + rail_width;
    uint32_t top = sdk_top(point);
    paint_dot(node, point);
    sdk_text_draw(node, display_timeline_item_title, sdk_point(left, top), sdk_style_strong);
    top += sdk_token(sdk_token_line_height_body);
    if (sdk_text_length(node, display_timeline_item_time) > 0) {
        sdk_text_draw(node, display_timeline_item_time, sdk_point(left, top), sdk_style_caption);
        top += sdk_token(sdk_token_line_height_caption);
    }
    if (sdk_child_count(node) > 0) {
        SdkNode body = sdk_child(node, 0);
        sdk_place(body, sdk_point(left, top), sdk_size(sdk_width(size) - display_less(sdk_width(size), rail_width), sdk_height(sdk_child_size(body))));
    }
    sdk_a11y(node, sdk_role_listitem, display_timeline_item_title);
}
