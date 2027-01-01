#include "parts.h"

enum {
    timeline_width = 320,
    rail_width = 32,
    dash_length = 4,
    dash_count = 4,
    said_most = 250
};

static uint32_t tail_height(SdkNode node) {
    return sdk_number(node, display_timeline_pending) != 0 ? dash_length * dash_count * display_halves : 0;
}

SdkSize display_timeline_measure(SdkNode node, SdkSize max) {
    uint32_t height = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        height += sdk_height(sdk_child_size(sdk_child(node, i)));
    }
    return sdk_size(display_fill(max, timeline_width), height + tail_height(node));
}

static bool alternate(SdkNode node) {
    return sdk_number(node, display_timeline_mode) == display_timeline_mode_alternate;
}

static uint32_t middle(uint32_t width) {
    return width > rail_width ? (width - rail_width) / display_halves : 0;
}

static uint32_t text_room(uint32_t width) {
    return width - display_less(width, rail_width);
}

void display_timeline_constrain(SdkNode node, SdkSize max) {
    uint32_t width = display_fill(max, timeline_width);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_constrain(sdk_child(node, i), sdk_size(alternate(node) ? middle(width) + rail_width : width, sdk_height(max)));
    }
}

void display_event_constrain(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) > 0) {
        sdk_constrain(sdk_child(node, 0), sdk_size(text_room(display_fill(max, timeline_width)), sdk_height(max)));
    }
}

static uint32_t place_item(SdkNode node, uint32_t index, SdkPoint point, uint32_t width) {
    uint32_t count = sdk_child_count(node);
    bool reverse = sdk_number(node, display_timeline_reverse) != 0;
    SdkNode item = sdk_child(node, reverse ? count - 1 - index : index);
    uint32_t height = sdk_height(sdk_child_size(item));
    if (!alternate(node)) {
        sdk_place(item, point, sdk_size(width, height));
        return height;
    }
    uint32_t start = index % display_halves == 0 ? middle(width) : 0;
    sdk_place(item, sdk_point(sdk_left(point) + start, sdk_top(point)), sdk_size(middle(width) + rail_width, height));
    return height;
}

static uint32_t shown_index(SdkNode timeline, SdkNode item) {
    uint32_t count = sdk_child_count(timeline);
    bool reverse = sdk_number(timeline, display_timeline_reverse) != 0;
    for (uint32_t i = 0; i < count; i++) {
        if (sdk_child(timeline, i) == item) {
            return reverse ? count - 1 - i : i;
        }
    }
    return 0;
}

static bool start_side(SdkNode item) {
    SdkNode timeline = sdk_parent(item);
    return timeline != sdk_node_none && alternate(timeline) && shown_index(timeline, item) % display_halves == 1;
}

void display_timeline_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    uint32_t offset = alternate(node) ? middle(sdk_width(size)) : 0;
    uint32_t rail = sdk_left(point) + offset + display_centered(rail_width, thin);
    uint32_t dot = sdk_token(sdk_token_line_height_body) / display_halves;
    uint32_t top = sdk_top(point);
    uint32_t solid = sdk_height(size) - display_less(sdk_height(size), tail_height(node));
    uint32_t end = solid > dot ? solid - dot : 0;
    sdk_rect(sdk_point(rail, sdk_top(point) + dot), sdk_size(thin, end), sdk_box_divider);
    for (uint32_t i = 0; i < dash_count && tail_height(node) > 0; i++) {
        uint32_t dash = sdk_top(point) + solid + dash_length * display_halves * i;
        sdk_rect(sdk_point(rail, dash), sdk_size(thin, dash_length), sdk_box_divider);
    }
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        top += place_item(node, i, sdk_point(sdk_left(point), top), sdk_width(size));
    }
    sdk_a11y(node, sdk_role_list, sdk_slot_count);
    sdk_a11y_state(node, sdk_number(node, display_timeline_reverse) != 0 ? sdk_a11y_drawn_order : 0, sdk_slot_count);
}

static uint32_t title_height(SdkNode node, uint32_t width) {
    return sdk_height(sdk_text_size(node, display_timeline_item_title, sdk_style_strong, text_room(width)));
}

static uint32_t time_height(SdkNode node, uint32_t width) {
    bool timed = sdk_text_length(node, display_timeline_item_time) > 0;
    return timed ? sdk_height(sdk_text_size(node, display_timeline_item_time, sdk_style_caption, text_room(width))) : 0;
}

static uint32_t content_height(SdkNode node, uint32_t width) {
    uint32_t body = sdk_child_count(node) > 0 ? sdk_height(sdk_child_size(sdk_child(node, 0))) : 0;
    return title_height(node, width) + time_height(node, width) + body + sdk_token(sdk_token_padding);
}

SdkSize display_event_measure(SdkNode node, SdkSize max) {
    uint32_t width = display_fill(max, timeline_width);
    return sdk_size(width, content_height(node, width));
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

static uint32_t text_left(SdkNode node, uint32_t slot, SdkPoint point, uint32_t width) {
    if (!start_side(node)) {
        return sdk_left(point) + rail_width;
    }
    uint32_t room = text_room(width);
    uint32_t text = sdk_width(sdk_text_size(node, slot, sdk_style_strong, room));
    return sdk_left(point) + room - display_less(room, text);
}

static void paint_texts(SdkNode node, SdkPoint point, uint32_t width) {
    uint32_t top = sdk_top(point);
    uint32_t room = text_room(width) << sdk_text_width_shift;
    SdkPoint title = sdk_point(text_left(node, display_timeline_item_title, point, width), top);
    sdk_text_draw_width(node, display_timeline_item_title, title, sdk_style_strong | room);
    top += title_height(node, width);
    if (sdk_text_length(node, display_timeline_item_time) > 0) {
        uint32_t left = text_left(node, display_timeline_item_time, point, width);
        sdk_text_draw_width(node, display_timeline_item_time, sdk_point(left, top), sdk_style_caption | room);
    }
}

static void say_slot(SdkNode node, uint32_t slot) {
    uint32_t length = sdk_text_copy(node, slot, 0);
    for (uint32_t place = 0; place < length; place++) {
        (void)sdk_scratch_put(sdk_text_byte(node, slot, place));
    }
}

static void say_event(SdkNode node) {
    uint32_t time = sdk_text_copy(node, display_timeline_item_time, 0);
    uint32_t title = sdk_text_copy(node, display_timeline_item_title, 0);
    if (time == 0 || title + time > said_most) {
        sdk_a11y(node, sdk_role_listitem, display_timeline_item_title);
        if (time > 0) {
            sdk_a11y_description(node, display_timeline_item_time);
        }
        return;
    }
    sdk_scratch_clear();
    say_slot(node, display_timeline_item_title);
    if (title > 0) {
        (void)sdk_scratch_put(',');
        (void)sdk_scratch_put(' ');
    }
    say_slot(node, display_timeline_item_time);
    sdk_a11y(node, sdk_role_listitem, sdk_ref_scratch);
}

void display_event_paint(SdkNode node, SdkPoint point, SdkSize size) {
    bool start = start_side(node);
    uint32_t room = sdk_width(size) - display_less(sdk_width(size), rail_width);
    uint32_t top = sdk_top(point) + title_height(node, sdk_width(size)) + time_height(node, sdk_width(size));
    paint_dot(node, sdk_point(sdk_left(point) + (start ? room : 0), sdk_top(point)));
    paint_texts(node, point, sdk_width(size));
    if (sdk_child_count(node) > 0) {
        SdkNode body = sdk_child(node, 0);
        uint32_t left = start ? sdk_left(point) : sdk_left(point) + rail_width;
        sdk_place(body, sdk_point(left, top), sdk_size(room, sdk_height(sdk_child_size(body))));
    }
    say_event(node);
}
