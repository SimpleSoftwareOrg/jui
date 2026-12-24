#include "parts.h"

static DockLayout arranged;

static uint32_t known_tabs(SdkNode node) {
    uint32_t tabs = sdk_option_count(node, dock_dock_tabs);
    uint32_t children = sdk_child_count(node);
    uint32_t count = tabs < children ? tabs : children - (children > 0 ? 1 : 0);
    return count < dock_nothing ? count : dock_nothing;
}

const DockLayout *dock_arranged(SdkNode node, SdkPoint point, SdkSize size) {
    uint8_t name[dock_name_most];
    SdkTextSpan text = {arranged.text, dock_text_most, 0};
    SdkTextSpan word = {name, dock_name_most, 0};
    uint32_t tabs = known_tabs(node);
    if (!dock_read(&arranged, sdk_text_copy(node, dock_dock_layout, &text))) {
        dock_one_group(&arranged, tabs);
        tabs = 0;
    }
    for (uint32_t i = 0; i < tabs; i++) {
        dock_know(&arranged, i, name, sdk_text_copy(node, sdk_option(dock_dock_tabs, i, sdk_option_value), &word));
    }
    dock_places(&arranged, point, size);
    return &arranged;
}

static SdkSize content_size(SdkSize group) {
    uint32_t strip = sdk_token(sdk_token_control_height);
    uint32_t height = sdk_height(group);
    return sdk_size(sdk_width(group), height > strip ? height - strip : 0);
}

void dock_constrain(SdkNode node, SdkSize max) {
    const DockLayout *layout = dock_arranged(node, 0, max);
    bool endless = sdk_height(max) >= sdk_pack_mask;
    sdk_scroller(node, sdk_axis_vertical);
    sdk_scroller(node, sdk_axis_horizontal);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        uint32_t group = i > 0 ? dock_group_of(layout, i - 1) : dock_nothing;
        if (group == dock_nothing) {
            sdk_hide(sdk_child(node, i));
        } else {
            SdkSize inner = content_size(layout->nodes[group].size);
            sdk_constrain(sdk_child(node, i), endless ? sdk_size(sdk_width(inner), sdk_pack_mask) : inner);
        }
    }
}

SdkSize dock_measure(SdkNode node, SdkSize max) {
    uint32_t least = sdk_height(dock_arranged(node, 0, max)->nodes[0].least);
    uint32_t height = least > dock_height_default ? least : dock_height_default;
    return sdk_size(sdk_width(max), height < sdk_height(max) ? height : sdk_height(max));
}

void dock_paint(SdkNode node, SdkPoint point, SdkSize size) {
    const DockLayout *layout = dock_arranged(node, point, size);
    sdk_clip(node, point, size);
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        uint32_t group = dock_group_of(layout, i - 1);
        if (group != dock_nothing) {
            const DockNode *place = &layout->nodes[group];
            SdkSize inner = content_size(place->size);
            uint32_t top = sdk_top(place->point) + sdk_height(place->size) - sdk_height(inner);
            dock_strip(node, layout, group);
            sdk_place(sdk_child(node, i), sdk_point(sdk_left(place->point), top), inner);
        }
    }
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}
