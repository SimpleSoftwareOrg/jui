#include "parts.h"

uint32_t chart_colour(uint32_t order) {
    return sdk_token(sdk_token_color_chart_1 + order % chart_palette_size);
}

uint32_t chart_series_colour(SdkNode node, uint32_t order) {
    int32_t choice = sdk_number(node, chart_series_color);
    uint32_t index = choice > chart_series_color_auto && choice <= chart_series_color_orange ? (uint32_t)(choice - chart_series_color_blue) : order;
    return chart_colour(index);
}

uint32_t chart_faded(uint32_t colour, uint32_t alpha) {
    return colour >> chart_alpha_bits << chart_alpha_bits | (alpha & chart_alpha_mask);
}

void chart_disc(uint32_t left, uint32_t top, uint32_t radius, uint32_t colour) {
    uint32_t quarters = radius * chart_quarter;
    sdk_arc(sdk_point(left, top), sdk_point(quarters, 0), sdk_point(0, sdk_turn_whole), colour);
}

void chart_block(SdkPoint corner, SdkPoint far, uint32_t colour) {
    uint32_t first = sdk_path_point(corner);
    sdk_path_point(far);
    sdk_fill(first, chart_halves, colour);
}
