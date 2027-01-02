#include "parts.h"

static const uint8_t places[chart_palette_size] = {
    [chart_series_color_blue - chart_series_color_blue] = chart_place_blue,
    [chart_series_color_green - chart_series_color_blue] = chart_place_green,
    [chart_series_color_gold - chart_series_color_blue] = chart_place_gold,
    [chart_series_color_red - chart_series_color_blue] = chart_place_red,
    [chart_series_color_cyan - chart_series_color_blue] = chart_place_cyan,
    [chart_series_color_purple - chart_series_color_blue] = chart_place_purple,
    [chart_series_color_magenta - chart_series_color_blue] = chart_place_magenta,
    [chart_series_color_orange - chart_series_color_blue] = chart_place_orange,
};

uint32_t chart_colour(uint32_t order) {
    return sdk_token(sdk_token_color_chart_1 + order % chart_palette_size);
}

uint32_t chart_slice_colour(uint32_t order, uint32_t count) {
    uint32_t over = count % chart_palette_size;
    uint32_t left = count - order;
    if (over == chart_palette_size - 1 && left <= chart_halves) {
        return chart_colour(order + 1);
    }
    return chart_colour(over == 1 && left == 1 && order > 0 ? chart_place_cyan : order);
}

uint32_t chart_series_colour(SdkNode node, uint32_t order) {
    int32_t choice = sdk_number(node, chart_series_color);
    bool named = choice > chart_series_color_auto && choice <= chart_series_color_orange;
    return chart_colour(named ? places[choice - chart_series_color_blue] : order);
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
    (void)sdk_path_point(far);
    sdk_fill(first, chart_halves, colour);
}
