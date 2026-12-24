#include "parts.h"

enum {
    dock_tenth = 10
};

typedef struct {
    uint32_t place;
    uint32_t role;
    uint32_t text;
    uint32_t flags;
    SdkPoint point;
    SdkSize size;
} Shown;

uint32_t dock_title(uint32_t tab) {
    return sdk_option(dock_dock_tabs, tab, sdk_option_title);
}

static void underline(const DockPanel *panel, uint32_t bar) {
    uint32_t thick = bar / dock_thin_parts;
    sdk_rect(panel->point + sdk_point(0, bar - thick), sdk_size(panel->width, thick), sdk_box_button_primary);
}

static void paint_title(SdkNode node, const DockPanel *panel, uint32_t bar, bool open) {
    uint32_t style = open ? sdk_style_strong : sdk_style_caption;
    SdkSize text = sdk_text_size(node, dock_title(panel->tab), style, 0);
    uint32_t line = sdk_height(text);
    uint32_t inset = dock_title_inset(panel->width, sdk_width(text), sdk_token(sdk_token_control_padding));
    uint32_t room = panel->width - inset * dock_halves;
    SdkPoint start = panel->point + sdk_point(inset, (bar - dock_less(line, bar)) / dock_halves);
    sdk_text_draw_width(node, dock_title(panel->tab), start, style | sdk_text_one_line | room << sdk_text_width_shift);
    if (open) {
        underline(panel, bar);
    }
}

static void show(SdkNode node, const DockLook *look, const Shown *shown) {
    if (shown->place == look->place) {
        sdk_rect(shown->point, shown->size, sdk_box_button_borderless | look->states << sdk_variant_shift);
    }
    if (shown->place == look->current && sdk_focus_visible(node) != 0) {
        uint32_t edge = sdk_token(sdk_token_focus_width);
        SdkSize inner = shown->size - sdk_size(edge, edge) * dock_halves;
        sdk_rect(shown->point + sdk_point(edge, edge), inner, sdk_box_button_borderless | sdk_variant_focused << sdk_variant_shift);
    }
    uint32_t entry = sdk_a11y_row(node, shown->place, 0, shown->role);
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, shown->point, shown->size);
        sdk_a11y_row_text(entry, shown->text);
        sdk_a11y_row_state(entry, shown->flags | (shown->place == look->current ? sdk_a11y_active : 0));
    }
}

static uint32_t hovered_place(SdkNode node, const DockLayout *layout) {
    SdkPoint where = sdk_hover_point(node);
    SdkPoint point = layout->nodes[0].point + where;
    return where != sdk_hover_none ? dock_place_at(layout, point) : dock_nothing;
}

DockLook dock_look(SdkNode node, const DockLayout *layout) {
    uint32_t current = dock_mark_of(node, layout);
    uint32_t hovered = hovered_place(node, layout);
    uint32_t pressed = sdk_pressed(node) != 0 ? dock_place_of(node, sdk_pressed_part()) : dock_nothing;
    uint32_t place = pressed != dock_nothing ? pressed : hovered;
    uint32_t states = (pressed != dock_nothing ? sdk_variant_pressed : 0) | (place == hovered ? sdk_variant_hover : 0);
    bool rests = place == dock_nothing;
    sdk_hover_takes(node, hovered != dock_nothing ? 1 : 0);
    return (DockLook){rests ? current : place, current, rests ? 0 : states};
}

void dock_strip(SdkNode node, const DockLayout *layout, uint32_t group, const DockLook *look) {
    const DockNode *place = &layout->nodes[group];
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    sdk_rect(place->point + sdk_point(0, place->strip - thin), sdk_size(sdk_width(place->size), thin), sdk_box_divider);
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        if (panel->group == group && panel->tab != dock_nothing) {
            bool open = panel->tab == dock_open_tab(layout, group);
            uint32_t flags = sdk_a11y_has_selected | (open ? sdk_a11y_selected : 0);
            SdkSize box = sdk_size(panel->width, layout->bar);
            show(node, look, &(Shown){panel->tab, sdk_role_tab, dock_title(panel->tab), flags, panel->point, box});
            paint_title(node, panel, layout->bar, open);
        }
    }
}

static void put_neighbour(SdkNode node, const DockLayout *layout, uint32_t part) {
    dock_put_slot(node, dock_title(dock_current(layout, dock_first_tab(layout, part))));
}

static void name_bar(SdkNode node, const DockLayout *layout, uint32_t bar) {
    sdk_scratch_clear();
    put_neighbour(node, layout, dock_before(layout, bar));
    dock_put(", ", 0);
    put_neighbour(node, layout, bar);
    dock_put(" ", dock_more((dock_bar_share(layout, bar) + dock_tenth / dock_halves) / dock_tenth, 1));
    dock_put(" %", 0);
}

static void paint_line(const DockSpot *spot, bool row, bool held) {
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    SdkPoint start = spot->point + dock_sized((dock_gap - thin) / dock_halves, 0, row);
    sdk_rect(start, dock_sized(thin, dock_along(spot->size, !row), row), held ? sdk_box_button_primary : sdk_box_divider);
}

void dock_paint_bars(SdkNode node, const DockLayout *layout, const DockLook *look) {
    for (uint32_t bar = 1; bar < layout->node_count; bar++) {
        if (dock_before(layout, bar) != 0) {
            uint32_t place = dock_bar_place(layout, bar);
            DockSpot spot = dock_bar_spot(layout, bar, 0);
            DockSpot area = dock_bar_spot(layout, bar, dock_bar_reach);
            name_bar(node, layout, bar);
            show(node, look, &(Shown){place, sdk_role_separator, sdk_ref_scratch, 0, spot.point, spot.size});
            paint_line(&spot, dock_bar_row(layout, bar), place == layout->held);
            sdk_drag_area(node, area.point, area.size);
        }
    }
}
