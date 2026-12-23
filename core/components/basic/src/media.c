#include "parts.h"

enum {
    avatar_size = 40,
    small_size = 80,
    medium_height = 160,
    large_height = 240,
    header_height = 200,
    video_width = 320,
    video_wide = 16,
    video_high = 9
};

static const uint8_t video_caption[] = "Video: not playable here";
static const uint8_t audio_caption[] = "AudioPlayer: not playable here";
static const uint8_t caption_suffix[] = ": not playable here";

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

_Static_assert((int)jui_basic_image_contain == sdk_fit_contain && (int)jui_basic_image_cover == sdk_fit_cover, "a fit goes to the host as its number");
_Static_assert((int)jui_basic_image_none == sdk_fit_none && (int)jui_basic_image_scale_down == sdk_fit_scale_down, "a fit goes to the host as its number");

static uint32_t image_fit(SdkNode node) {
    uint32_t fit = (uint32_t)sdk_number(node, jui_basic_image_fit);
    return fit <= sdk_fit_scale_down && fit != jui_basic_image_fill ? fit : sdk_fit_fill;
}

void basic_image_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_image(node, jui_basic_image_url | image_fit(node) << sdk_fit_shift, point, size);
    sdk_a11y(node, sdk_role_image, jui_basic_image_description);
}

SdkSize basic_video_measure(SdkNode node, SdkSize max) {
    (void)node;
    uint32_t width = sdk_width(max) < sdk_pack_mask ? sdk_width(max) : video_width;
    return sdk_size(width, width * video_high / video_wide);
}

static void append_bytes(const uint8_t *bytes, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        if (sdk_scratch_put(bytes[i]) == 0) {
            return;
        }
    }
}

static void append_slot(SdkNode node, uint32_t slot) {
    for (uint32_t i = 0;; i++) {
        uint32_t byte = sdk_text_byte(node, slot, i);
        if (byte == sdk_byte_end || sdk_scratch_put(byte) == 0) {
            return;
        }
    }
}

static void build_video_caption(void) {
    sdk_scratch_clear();
    append_bytes(video_caption, sizeof video_caption - 1);
}

static void build_audio_caption(SdkNode node) {
    sdk_scratch_clear();
    if (sdk_text_length(node, jui_basic_audio_description) == 0) {
        append_bytes(audio_caption, sizeof audio_caption - 1);
        return;
    }
    append_slot(node, jui_basic_audio_description);
    append_bytes(caption_suffix, sizeof caption_suffix - 1);
}

void basic_video_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (sdk_text_length(node, jui_basic_video_poster) > 0) {
        sdk_image(node, jui_basic_video_poster, point, size);
    } else {
        sdk_rect(point, size, sdk_box_placeholder);
    }
    build_video_caption();
    SdkSize text = sdk_text_size(node, sdk_ref_scratch, sdk_style_caption, 0);
    uint32_t left = sdk_left(point) + basic_centered(sdk_width(size), sdk_width(text));
    uint32_t top = sdk_top(point) + basic_centered(sdk_height(size), sdk_height(text));
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(left, top), sdk_style_caption | sdk_text_one_line);
    sdk_a11y(node, sdk_role_group, sdk_ref_scratch);
}

SdkSize basic_audio_measure(SdkNode node, SdkSize max) {
    uint32_t height = sdk_token(sdk_token_control_height);
    build_audio_caption(node);
    uint32_t text = sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_body, 0));
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t natural = text + padding * basic_halves;
    return sdk_size(sdk_width(max) < sdk_pack_mask ? sdk_width(max) : natural, height);
}

void basic_audio_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t height = sdk_height(size);
    uint32_t padding = sdk_token(sdk_token_control_padding);
    sdk_rect(point, size, sdk_box_field);
    build_audio_caption(node);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    SdkPoint text = sdk_point(sdk_left(point) + padding, sdk_top(point) + basic_centered(height, line));
    sdk_text_draw(node, sdk_ref_scratch, text, sdk_style_body | sdk_text_one_line);
    sdk_a11y(node, sdk_role_group, sdk_ref_scratch);
}
