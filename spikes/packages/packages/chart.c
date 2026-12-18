#include "chart.h"

#include "sdk_abi.h"

enum {
    chart_bar = 0,
    chart_component_count = 1,
    chart_bar_cap = 2048,
    chart_axis_thickness = 1
};

static uint16_t chart_bar_heights[chart_bar_cap];

static uint32_t bar_count(SdkNode node) {
    uint32_t count = sdk_data_count(node);
    return count < chart_bar_cap ? count : chart_bar_cap;
}

static uint32_t plot_height(SdkNode node) {
    int32_t extent = sdk_number(node, sdk_number_extent);
    return extent > 0 ? (uint32_t)extent : 0;
}

static SdkSize bar_measure(SdkNode node) {
    uint32_t step = sdk_token(sdk_token_bar_width) + sdk_token(sdk_token_gap);
    uint32_t padding = sdk_token(sdk_token_padding);
    SdkSize title = sdk_text_size(node, sdk_text_primary, sdk_style_strong);
    uint32_t width = 2 * padding + bar_count(node) * step;
    width = sdk_width(title) + 2 * padding > width ? sdk_width(title) + 2 * padding : width;
    return sdk_size(width, 2 * padding + sdk_height(title) + plot_height(node));
}

static uint32_t largest_value(SdkNode node, uint32_t count) {
    uint32_t largest = 1;
    for (uint32_t i = 0; i < count; i++) {
        int32_t value = sdk_data_value(node, i);
        largest = value > 0 && (uint32_t)value > largest ? (uint32_t)value : largest;
    }
    return largest;
}

static void scale_bars(SdkNode node, uint32_t count, uint32_t height) {
    uint32_t largest = largest_value(node, count);
    for (uint32_t i = 0; i < count; i++) {
        int32_t value = sdk_data_value(node, i);
        uint32_t positive = value > 0 ? (uint32_t)value : 0;
        chart_bar_heights[i] = (uint16_t)(positive * height / largest);
    }
}

static void draw_bars(SdkPoint base, uint32_t count) {
    uint32_t bar_width = sdk_token(sdk_token_bar_width);
    uint32_t step = bar_width + sdk_token(sdk_token_gap);
    for (uint32_t i = 0; i < count; i++) {
        uint32_t height = chart_bar_heights[i];
        SdkPoint corner = sdk_point(sdk_left(base) + i * step, sdk_top(base) - height);
        sdk_rect(corner, sdk_size(bar_width, height), sdk_box_bar);
    }
}

static void bar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t padding = sdk_token(sdk_token_padding);
    uint32_t count = bar_count(node);
    uint32_t height = plot_height(node);
    SdkSize title = sdk_text_size(node, sdk_text_primary, sdk_style_strong);
    uint32_t left = sdk_left(point) + padding;
    uint32_t baseline = sdk_top(point) + padding + sdk_height(title) + height;
    sdk_rect(point, size, sdk_box_surface);
    sdk_text_draw(node, sdk_text_primary, sdk_point(left, sdk_top(point) + padding), sdk_style_strong);
    scale_bars(node, count, height);
    draw_bars(sdk_point(left, baseline), count);
    sdk_rect(sdk_point(left, baseline), sdk_size(sdk_width(size) - 2 * padding, chart_axis_thickness), sdk_box_axis);
    sdk_a11y(node, sdk_role_image, sdk_text_primary);
}

static const SdkComponent chart_components[chart_component_count] = {
    [chart_bar] = {bar_measure, bar_paint},
};

static const SdkPackage chart_descriptor = {sdk_abi_hash, catalog_hash_chart, chart_component_count, chart_components};

const SdkPackage *chart_package(void) {
    return &chart_descriptor;
}
