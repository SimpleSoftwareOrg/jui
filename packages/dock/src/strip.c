#include "parts.h"

uint32_t dock_title(uint32_t tab) {
    return sdk_option(dock_dock_tabs, tab, sdk_option_title);
}

static SdkSize box_of(const DockPanel *panel) {
    return sdk_size(panel->width, sdk_token(sdk_token_control_height));
}

static void announce(SdkNode node, const DockPanel *panel, uint32_t flags) {
    uint32_t entry = sdk_a11y_row(node, panel->tab, 0, sdk_role_tab);
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, panel->point, box_of(panel));
        sdk_a11y_row_text(entry, dock_title(panel->tab));
        sdk_a11y_row_state(entry, flags | sdk_a11y_has_selected);
    }
}

static void underline(const DockPanel *panel) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t thick = bar / dock_thin_parts;
    sdk_rect(sdk_point(sdk_left(panel->point), sdk_top(panel->point) + bar - thick), sdk_size(panel->width, thick), sdk_box_button_primary);
}

static void paint_title(SdkNode node, const DockPanel *panel, bool open) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t style = open ? sdk_style_strong : sdk_style_caption;
    SdkSize text = sdk_text_size(node, dock_title(panel->tab), style, 0);
    uint32_t line = sdk_height(text);
    uint32_t inset = dock_title_inset(panel->width, sdk_width(text), sdk_token(sdk_token_control_padding));
    uint32_t room = panel->width - inset * dock_halves;
    SdkPoint start = sdk_point(sdk_left(panel->point) + inset, sdk_top(panel->point) + (bar > line ? (bar - line) / dock_halves : 0));
    sdk_text_draw_width(node, dock_title(panel->tab), start, style | sdk_text_one_line | room << sdk_text_width_shift);
    if (open) {
        underline(panel);
    }
}

static void ring(const DockPanel *panel) {
    uint32_t edge = sdk_token(sdk_token_focus_width);
    uint32_t both = edge * dock_halves;
    SdkSize inner = sdk_size(panel->width - dock_less(both, panel->width), sdk_token(sdk_token_control_height) - both);
    SdkPoint corner = sdk_point(sdk_left(panel->point) + edge, sdk_top(panel->point) + edge);
    sdk_rect(corner, inner, sdk_box_button_borderless | sdk_variant_focused << sdk_variant_shift);
}

static void paint_tab(SdkNode node, const DockPanel *panel, const DockLook *look, bool open) {
    bool current = panel->tab == look->current;
    if (panel->tab == look->tab) {
        sdk_rect(panel->point, box_of(panel), sdk_box_button_borderless | look->states << sdk_variant_shift);
    }
    if (current && sdk_focus_visible(node) != 0) {
        ring(panel);
    }
    paint_title(node, panel, open);
    announce(node, panel, (open ? sdk_a11y_selected : 0) | (current ? sdk_a11y_active : 0));
}

static uint32_t hovered_tab(SdkNode node, const DockLayout *layout) {
    SdkPoint where = sdk_hover_point(node);
    SdkPoint corner = layout->nodes[0].point;
    SdkPoint point = sdk_point(sdk_left(corner) + sdk_left(where), sdk_top(corner) + sdk_top(where));
    return where != sdk_hover_none ? dock_tab_at(layout, point) : dock_nothing;
}

DockLook dock_look(SdkNode node, const DockLayout *layout) {
    uint32_t current = dock_current(layout, dock_tab_of(node, sdk_mark(node)));
    uint32_t hovered = hovered_tab(node, layout);
    uint32_t pressed = sdk_pressed(node) != 0 ? dock_tab_of(node, sdk_pressed_part()) : dock_nothing;
    uint32_t tab = pressed != dock_nothing ? pressed : hovered;
    uint32_t states = (pressed != dock_nothing ? sdk_variant_pressed : 0) | (tab == hovered ? sdk_variant_hover : 0);
    bool rests = tab == dock_nothing;
    sdk_hover_takes(node, hovered != dock_nothing ? 1 : 0);
    return (DockLook){rests ? current : tab, current, rests ? 0 : states};
}

void dock_strip(SdkNode node, const DockLayout *layout, uint32_t group, const DockLook *look) {
    const DockNode *place = &layout->nodes[group];
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    SdkPoint line = sdk_point(sdk_left(place->point), sdk_top(place->point) + place->strip - thin);
    sdk_rect(line, sdk_size(sdk_width(place->size), thin), sdk_box_divider);
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        if (panel->group == group && panel->tab != dock_nothing) {
            paint_tab(node, panel, look, panel->tab == dock_open_tab(layout, group));
        }
    }
}
