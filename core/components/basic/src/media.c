#include "parts.h"

enum {
    avatar_size = 40,
    small_size = 80,
    medium_height = 160,
    large_height = 240,
    header_height = 200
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
