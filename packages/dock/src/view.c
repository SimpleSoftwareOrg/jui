#include "parts.h"

static DockLayout arranged;

static void know_tabs(SdkNode node) {
    uint8_t name[dock_name_most];
    SdkTextSpan word = {name, dock_name_most, 0};
    for (uint32_t i = 0; i < arranged.known; i++) {
        dock_know(&arranged, i, name, sdk_text_copy(node, sdk_option(dock_dock_tabs, i, sdk_option_value), &word));
    }
}

static void read_keys(SdkNode node) {
    arranged.known = dock_known_tabs(node) & dock_byte_mask;
    for (uint32_t i = 0; i < arranged.known; i++) {
        arranged.keys[i] = dock_part_of(node, i);
    }
}

SdkTextSpan dock_text_room(void) {
    return (SdkTextSpan){arranged.text, dock_text_most, 0};
}

const DockLayout *dock_settled(SdkNode node) {
    SdkTextSpan text = dock_text_room();
    read_keys(node);
    bool good = dock_read(&arranged, sdk_text_copy(node, dock_dock_layout, &text));
    if (good) {
        know_tabs(node);
    } else {
        dock_one_group(&arranged, arranged.known);
    }
    dock_forget_opened(node, &arranged);
    uint32_t before = dock_state(node, &arranged);
    uint32_t state = good ? dock_settle(&arranged, before) : before;
    dock_choose(&arranged, state);
    dock_set_state(node, &arranged, before == 0 ? 0 : state);
    return &arranged;
}

void dock_open(SdkNode node, uint32_t tab) {
    uint32_t held = dock_settle(&arranged, 0);
    uint32_t state = dock_pick(&arranged, dock_state(node, &arranged) | held, tab);
    dock_choose(&arranged, state);
    dock_set_state(node, &arranged, state);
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
        dock_flow(&arranged, i);
    }
}

const DockLayout *dock_arranged(SdkNode node, SdkPoint point, SdkSize size) {
    (void)dock_settled(node);
    dock_grab(node, &arranged);
    arranged.bar = sdk_token(sdk_token_control_height) & dock_half_mask;
    dock_arrange(&arranged, dock_place_of(node, sdk_anchor(node)), point, size);
    dock_lose(node, &arranged);
    dock_forget_mark(node, &arranged);
    if (arranged.stacked && dock_state(node, &arranged) == 0) {
        dock_set_state(node, &arranged, dock_settle(&arranged, 0));
    }
    if (arranged.stacked && arranged.opened != dock_nothing) {
        sdk_set_anchor(node, dock_part_of(node, arranged.opened));
    }
    flow_tabs(node);
    return &arranged;
}

const DockLayout *dock_drawn(SdkNode node) {
    return dock_arranged(node, 0, sdk_child_size(node));
}

static DockSpot content_of(SdkNode node, const DockLayout *layout, uint32_t child) {
    uint32_t group = dock_group_of(layout, child - 1);
    if (group == dock_nothing) {
        sdk_hide(sdk_child(node, child));
        return (DockSpot){0, 0};
    }
    const DockNode *place = &layout->nodes[group];
    SdkSize tabs = sdk_size(0, dock_less(place->strip, sdk_height(place->size)));
    return (DockSpot){place->point + tabs, place->size - tabs};
}

void dock_constrain(SdkNode node, SdkSize max) {
    const DockLayout *layout = dock_arranged(node, 0, max);
    bool endless = sdk_height(max) >= sdk_pack_mask;
    sdk_scroller(node, sdk_axis_vertical);
    sdk_scroller(node, sdk_axis_horizontal);
    if (layout->phase == dock_drags) {
        sdk_overlay(sdk_child(node, 0), sdk_overlay_anchored);
    } else if (layout->phase != dock_unheard) {
        sdk_hide(sdk_child(node, 0));
    }
    for (uint32_t i = 1; i < sdk_child_count(node); i++) {
        DockSpot inner = content_of(node, layout, i);
        if (inner.size != 0) {
            sdk_constrain(sdk_child(node, i), endless ? sdk_size(sdk_width(inner.size), sdk_pack_mask) : inner.size);
        }
    }
}

SdkSize dock_measure(SdkNode node, SdkSize max) {
    uint32_t least = sdk_height(dock_arranged(node, 0, max)->nodes[0].least);
    return sdk_size(sdk_width(max), dock_less(dock_more(least, dock_height_default), sdk_height(max)));
}

static void place_mark(SdkNode node, const DockLayout *layout) {
    const DockNode *dock = &layout->nodes[0];
    uint32_t height = layout->phase == dock_drags ? sdk_height(dock->size) : dock_less(layout->bar, sdk_height(dock->size));
    SdkPoint start = dock->point + sdk_point(0, sdk_height(dock->size) - height);
    sdk_place(sdk_child(node, 0), start, sdk_size(sdk_width(dock->size), height));
    if (layout->phase >= dock_asks) {
        sdk_wake_after(node, (layout->phase == dock_asks ? dock_answer_ms : dock_told_ms) - layout->waited);
    }
}

static void take_focus(SdkNode node, const DockLayout *layout) {
    const DockNode *dock = &layout->nodes[0];
    uint32_t strips = layout->node_count == 1 ? dock_strips_height(layout) : sdk_pack_mask;
    uint32_t height = dock_less(strips, sdk_height(dock->size));
    if (dock->parts > 0) {
        sdk_focus(node, dock->point, sdk_size(sdk_width(dock->size), height));
    }
}

void dock_paint(SdkNode node, SdkPoint point, SdkSize size) {
    const DockLayout *layout = dock_arranged(node, point, size);
    DockLook look = dock_look(node, layout);
    sdk_clip(node, point, size);
    for (uint32_t i = 1; i < dock_more(sdk_child_count(node), layout->known + 1); i++) {
        DockSpot inner = content_of(node, layout, i);
        if (inner.size != 0) {
            dock_strip(node, layout, dock_group_with(layout, i - 1), &look);
            sdk_place(sdk_child(node, i), inner.point, inner.size);
        }
    }
    dock_paint_bars(node, layout, &look);
    place_mark(node, layout);
    take_focus(node, layout);
    sdk_a11y(node, sdk_role_tablist, sdk_slot_count);
}
