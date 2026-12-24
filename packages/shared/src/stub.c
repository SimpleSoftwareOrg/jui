#include "packages/shared/shared.h"

void shared_stub_constrain_children(SdkNode node, SdkSize max) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_constrain(sdk_child(node, i), max);
    }
}

SdkSize shared_stub_measure(SdkNode node, uint32_t slot, SdkSize max) {
    return sdk_text_size(node, slot, sdk_style_body, sdk_width(max));
}

void shared_stub_paint(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size) {
    sdk_text_draw_width(node, slot, point, sdk_style_body | sdk_width(size) << sdk_text_width_shift);
    sdk_a11y(node, sdk_role_text, slot);
}

SdkSize shared_stub_measure_all(SdkNode node, uint32_t slot, SdkSize max) {
    SdkSize words = shared_stub_measure(node, slot, max);
    uint32_t width = sdk_width(words);
    uint32_t height = sdk_height(words);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkSize child = sdk_child_size(sdk_child(node, i));
        width = sdk_width(child) > width ? sdk_width(child) : width;
        height += sdk_height(child);
    }
    return sdk_size(width, height);
}

void shared_stub_paint_all(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size) {
    uint32_t top = sdk_top(point) + sdk_height(shared_stub_measure(node, slot, size));
    shared_stub_paint(node, slot, point, size);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t height = sdk_height(sdk_child_size(child));
        sdk_place(child, sdk_point(sdk_left(point), top), sdk_size(sdk_width(size), height));
        top += height;
    }
}
