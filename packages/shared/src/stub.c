#include "packages/shared/shared.h"

void shared_stub_hide_children(SdkNode node) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        sdk_hide(sdk_child(node, i));
    }
}

SdkSize shared_stub_measure(SdkNode node, uint32_t slot, SdkSize max) {
    return sdk_text_size(node, slot, sdk_style_body, sdk_width(max));
}

void shared_stub_paint(SdkNode node, uint32_t slot, SdkPoint point, SdkSize size) {
    sdk_text_draw_width(node, slot, point, sdk_style_body | sdk_width(size) << sdk_text_width_shift);
    sdk_a11y(node, sdk_role_text, slot);
}
