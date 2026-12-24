#include "parts.h"

static DockLayout arranged;

static uint32_t known_tabs(SdkNode node) {
    uint32_t children = sdk_child_count(node);
    return dock_less(dock_less(sdk_option_count(node, dock_dock_tabs), children > 0 ? children - 1 : 0), dock_known_most);
}

uint32_t dock_part_of(SdkNode node, uint32_t tab) {
    return (sdk_identity(sdk_child(node, tab + 1)) >> dock_identity_shift & UINT32_MAX) + 1;
}

uint32_t dock_tab_of(SdkNode node, uint32_t part) {
    for (uint32_t tab = 0; tab < known_tabs(node); tab++) {
        if (dock_part_of(node, tab) == part) {
            return tab;
        }
    }
    return dock_nothing;
}

uint32_t dock_mark_of(SdkNode node, const DockLayout *layout) {
    return dock_marked(layout, dock_tab_of(node, sdk_mark(node)), dock_tab_of(node, sdk_anchor(node)));
}

static void know_tabs(SdkNode node) {
    uint8_t name[dock_name_most];
    SdkTextSpan word = {name, dock_name_most, 0};
    for (uint32_t i = 0; i < known_tabs(node); i++) {
        dock_know(&arranged, i, name, sdk_text_copy(node, sdk_option(dock_dock_tabs, i, sdk_option_value), &word));
    }
}

const DockLayout *dock_settled(SdkNode node) {
    SdkTextSpan text = {arranged.text, dock_text_most, 0};
    if (dock_read(&arranged, sdk_text_copy(node, dock_dock_layout, &text))) {
        know_tabs(node);
        sdk_set_state(node, dock_settle(&arranged, sdk_state(node)));
    } else {
        dock_one_group(&arranged, known_tabs(node));
    }
    dock_choose(&arranged, sdk_state(node));
    return &arranged;
}

static void flow_tabs(SdkNode node) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    for (uint32_t i = 0; i < arranged.panel_count; i++) {
        DockPanel *panel = &arranged.panels[i];
        if (panel->tab != dock_nothing) {
            uint32_t text = sdk_width(sdk_text_size(node, dock_title(panel->tab), sdk_style_strong, 0));
            panel->width = dock_less(text + padding * dock_halves, dock_half_mask) & dock_half_mask;
        }
    }
    for (uint32_t i = 0; i < arranged.node_count; i++) {
        if (arranged.nodes[i].kind == dock_group && arranged.nodes[i].parts > 0) {
            dock_flow(&arranged, i);
        }
    }
}

const DockLayout *dock_arranged(SdkNode node, SdkPoint point, SdkSize size) {
    dock_settled(node);
    arranged.bar = sdk_token(sdk_token_control_height) & dock_half_mask;
    dock_arrange(&arranged, dock_tab_of(node, sdk_anchor(node)), point, size);
    if (arranged.stacked && arranged.opened != dock_nothing) {
        sdk_set_anchor(node, dock_part_of(node, arranged.opened));
    }
    flow_tabs(node);
    return &arranged;
}

static SdkSize content_size(const DockNode *group) {
    uint32_t height = sdk_height(group->size);
    return sdk_size(sdk_width(group->size), height - dock_less(group->strip, height));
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
            SdkSize inner = content_size(&layout->nodes[group]);
            sdk_constrain(sdk_child(node, i), endless ? sdk_size(sdk_width(inner), sdk_pack_mask) : inner);
        }
    }
}

SdkSize dock_measure(SdkNode node, SdkSize max) {
    uint32_t least = sdk_height(dock_arranged(node, 0, max)->nodes[0].least);
    return sdk_size(sdk_width(max), dock_less(dock_more(least, dock_height_default), sdk_height(max)));
}

static void place_content(SdkNode child, const DockNode *group) {
    SdkSize inner = content_size(group);
    uint32_t top = sdk_top(group->point) + sdk_height(group->size) - sdk_height(inner);
    sdk_place(child, sdk_point(sdk_left(group->point), top), inner);
}

void dock_paint(SdkNode node, SdkPoint point, SdkSize size) {
    const DockLayout *layout = dock_arranged(node, point, size);
    DockLook look = dock_look(node, layout);
    sdk_clip(node, point, size);
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        uint32_t group = dock_group_of(layout, i - 1);
        if (group != dock_nothing) {
            dock_strip(node, layout, group, &look);
            place_content(sdk_child(node, i), &layout->nodes[group]);
        } else {
            sdk_hide(sdk_child(node, i));
        }
    }
    if (dock_current(layout, dock_nothing) != dock_nothing) {
        sdk_focus(node, point, sdk_size(sdk_width(size), dock_less(dock_strips_height(layout), sdk_height(size))));
    }
    sdk_a11y(node, sdk_role_tablist, sdk_slot_count);
}
