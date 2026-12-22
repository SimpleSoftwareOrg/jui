#include "parts.h"

static uint32_t host_page(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    uint32_t wanted = sdk_text_hash(node, nav_nav_host_route);
    uint32_t routes = nav_less(sdk_option_count(node, nav_nav_host_routes), count);
    uint32_t page = 0;
    for (uint32_t i = routes; i > 0; i--) {
        bool same = sdk_text_hash(node, sdk_option(nav_nav_host_routes, i - 1, sdk_option_value)) == wanted;
        page = same ? i - 1 : page;
    }
    return page;
}

void nav_host_constrain(SdkNode node, SdkSize max) {
    uint32_t page = host_page(node);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        if (i == page) {
            sdk_constrain(sdk_child(node, i), max);
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
}

SdkSize nav_host_measure(SdkNode node, SdkSize max) {
    if (sdk_child_count(node) == 0) {
        return 0;
    }
    SdkSize page = sdk_child_size(sdk_child(node, host_page(node)));
    return sdk_size(nav_more(sdk_width(page), sdk_width(max) < sdk_pack_mask ? sdk_width(max) : 0), sdk_height(page));
}

void nav_host_paint(SdkNode node, SdkPoint point, SdkSize size) {
    sdk_clip(node, point, size);
    if (sdk_child_count(node) > 0) {
        sdk_place(sdk_child(node, host_page(node)), point, size);
    }
    sdk_escape_target(node);
    nav_host_history(node);
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}
