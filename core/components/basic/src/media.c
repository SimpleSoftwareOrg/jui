#include "parts.h"

enum {
    avatar_size = 40,
    small_size = 80,
    medium_height = 160,
    large_height = 240,
    header_height = 200,
    video_width = 320,
    video_wide = 16,
    video_high = 9,
    play_scale = 2,
    play_icon = 36
};

static uint32_t image_height(SdkNode node) {
    switch (sdk_number(node, jui_basic_image_variant)) {
    case jui_basic_image_icon: return sdk_token(sdk_token_icon_size);
    case jui_basic_image_avatar: return avatar_size;
    case jui_basic_image_small: return small_size;
    case jui_basic_image_large: return large_height;
    case jui_basic_image_header: return header_height;
    default: return medium_height;
    }
}

static bool square(SdkNode node) {
    int32_t variant = sdk_number(node, jui_basic_image_variant);
    return variant == jui_basic_image_icon || variant == jui_basic_image_avatar || variant == jui_basic_image_small;
}

SdkSize basic_image_measure(SdkNode node, SdkSize max) {
    uint32_t height = image_height(node);
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : height;
    return sdk_size(square(node) ? height : width, height);
}

void basic_image_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_image(node, jui_basic_image_url, point, size);
    sdk_a11y(node, sdk_role_image, jui_basic_image_description);
}

SdkSize basic_video_measure(SdkNode node, SdkSize max) {
    (void)node;
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : video_width;
    return sdk_size(width, width * video_high / video_wide);
}

static void draw_play(SdkPoint point, SdkSize size, uint32_t mark) {
    uint32_t left = sdk_left(point) + basic_centered(sdk_width(size), mark);
    uint32_t top = sdk_top(point) + basic_centered(sdk_height(size), mark);
    sdk_icon(sdk_point(left, top), sdk_size(mark, mark), play_icon, sdk_style_body);
}

void basic_video_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_text_length(node, jui_basic_video_poster) > 0) {
        sdk_image(node, jui_basic_video_poster, point, size);
    } else {
        sdk_rect(point, size, sdk_box_placeholder);
    }
    draw_play(point, size, sdk_token(sdk_token_icon_size) * play_scale);
    sdk_a11y(node, sdk_role_image, sdk_slot_count);
}

SdkSize basic_audio_measure(SdkNode node, SdkSize max) {
    uint32_t height = sdk_token(sdk_token_control_height);
    uint32_t text = sdk_width(sdk_text_size(node, jui_basic_audio_description, sdk_style_body, sdk_pack_mask));
    uint32_t natural = height + text + sdk_token(sdk_token_control_padding) * basic_halves;
    return sdk_size(sdk_width(max) < sdk_pack_mask ? sdk_width(max) : natural, height);
}

void basic_audio_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t height = sdk_height(size);
    uint32_t mark = sdk_token(sdk_token_icon_size);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    sdk_rect(point, size, sdk_box_field);
    draw_play(sdk_point(sdk_left(point) + padding, sdk_top(point)), sdk_size(mark, height), mark);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    SdkPoint text = sdk_point(sdk_left(point) + padding * basic_halves + mark, sdk_top(point) + basic_centered(height, line));
    sdk_text_draw(node, jui_basic_audio_description, text, sdk_style_body);
    sdk_a11y(node, sdk_role_group, jui_basic_audio_description);
}
