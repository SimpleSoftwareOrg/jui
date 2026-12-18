#include "parts.h"

static uint32_t host_page(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    uint32_t page = sdk_state(node);
    return page < count ? page : 0;
}

SdkSize nav_host_measure(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) == 0) {
        return 0;
    }
    SdkSize page = sdk_child_size(sdk_child(node, host_page(node)));
    return sdk_size(nav_more(sdk_width(page), sdk_width(max) < sdk_pack_mask ? sdk_width(max) : 0), sdk_height(page));
}

void nav_host_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t page = host_page(node);
    sdk_clip(node, point, size);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (i == page) {
            sdk_place(sdk_child(node, i), point, size);
        } else {
            nav_hide(sdk_child(node, i));
        }
    }
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}
