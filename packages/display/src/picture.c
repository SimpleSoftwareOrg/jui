#include "parts.h"

static uint32_t ratio_of(SdkNode node) {
    int32_t ratio = sdk_number_scaled(node, display_picture_ratio, display_ratio_scale);
    if (ratio <= 0) {
        return display_ratio_unset;
    }
    return display_more(display_ratio_least, display_less((uint32_t)ratio, display_ratio_most));
}

SdkSize display_picture_measure(SdkNode node, SdkSize max) {
    uint32_t width = display_fill(max, display_picture_width);
    uint32_t height = display_less(width * display_ratio_scale / ratio_of(node), sdk_pack_mask);
    return sdk_size(width, height);
}

_Static_assert((int)display_picture_fit_contain == sdk_fit_contain && (int)display_picture_fit_cover == sdk_fit_cover, "a fit is its number");
_Static_assert((int)display_picture_fit_none == sdk_fit_none && (int)display_picture_fit_scale_down == sdk_fit_scale_down, "a fit is its number");

static uint32_t fit_of(SdkNode node) {
    int32_t fit = sdk_number(node, display_picture_fit);
    if (fit == display_picture_fit_fill) {
        return sdk_fit_fill;
    }
    return fit > 0 ? (uint32_t)fit : sdk_fit_contain;
}

void display_picture_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_image(node, display_picture_url | fit_of(node) << sdk_fit_shift, point, size);
    sdk_a11y(node, sdk_role_image, display_picture_description);
}
