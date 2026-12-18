#include "basic.h"

#include "sdk_abi.h"

enum {
    basic_text = 0,
    basic_button = 1,
    basic_row = 2,
    basic_component_count = 3
};

static uint32_t text_style(SdkNode node) {
    return (uint32_t)sdk_number(node, sdk_number_variant) % sdk_style_count;
}

static SdkSize text_measure(SdkNode node) {
    return sdk_text_size(node, sdk_text_primary, text_style(node));
}

static void text_paint(SdkNode node, SdkPoint point, SdkSize size) {
    (void)size;
    sdk_text_draw(node, sdk_text_primary, point, text_style(node));
    sdk_a11y(node, sdk_role_text, sdk_text_primary);
}

static SdkSize button_measure(SdkNode node) {
    SdkSize label = sdk_text_size(node, sdk_text_primary, sdk_style_strong);
    uint32_t padding = sdk_token(sdk_token_padding);
    return sdk_size(sdk_width(label) + 2 * padding, sdk_token(sdk_token_control_height));
}

static uint32_t button_box(SdkNode node) {
    return sdk_number(node, sdk_number_variant) != 0 ? sdk_box_button_primary : sdk_box_button;
}

static void button_paint(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize label = sdk_text_size(node, sdk_text_primary, sdk_style_strong);
    uint32_t left = sdk_left(point) + (sdk_width(size) - sdk_width(label)) / 2;
    uint32_t top = sdk_top(point) + (sdk_height(size) - sdk_height(label)) / 2;
    sdk_rect(point, size, button_box(node));
    sdk_text_draw(node, sdk_text_primary, sdk_point(left, top), sdk_style_strong);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_button, sdk_text_primary);
}

static SdkSize row_measure(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    uint32_t width = 0;
    uint32_t height = 0;
    for (uint32_t i = 0; i < count; i++) {
        SdkSize child = sdk_child_size(sdk_child(node, i));
        width += sdk_width(child);
        height = sdk_height(child) > height ? sdk_height(child) : height;
    }
    uint32_t gaps = count > 0 ? count - 1 : 0;
    return sdk_size(width + gaps * sdk_token(sdk_token_gap), height);
}

static void row_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t count = sdk_child_count(node);
    uint32_t left = sdk_left(point);
    uint32_t gap = sdk_token(sdk_token_gap);
    for (uint32_t i = 0; i < count; i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize child_size = sdk_child_size(child);
        uint32_t top = sdk_top(point) + (sdk_height(size) - sdk_height(child_size)) / 2;
        sdk_place(child, sdk_point(left, top), child_size);
        left += sdk_width(child_size) + gap;
    }
    sdk_a11y(node, sdk_role_group, sdk_text_primary);
}

static const SdkComponent basic_components[basic_component_count] = {
    [basic_text] = {text_measure, text_paint},
    [basic_button] = {button_measure, button_paint},
    [basic_row] = {row_measure, row_paint},
};

static const SdkPackage basic_descriptor = {sdk_abi_hash, catalog_hash_basic, basic_component_count, basic_components};

const SdkPackage *basic_package(void) {
    return &basic_descriptor;
}
