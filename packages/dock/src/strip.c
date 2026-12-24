#include "parts.h"

typedef struct {
    SdkPoint point;
    uint32_t width;
    uint32_t tab;
    bool open;
} DockTitle;

static uint32_t title_of(uint32_t tab) {
    return sdk_option(dock_dock_tabs, tab, sdk_option_title);
}

static uint32_t natural_width(SdkNode node, uint32_t tab) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    return sdk_width(sdk_text_size(node, title_of(tab), sdk_style_strong, 0)) + padding * dock_halves;
}

static uint32_t strip_need(SdkNode node, const DockLayout *layout, uint32_t group) {
    uint32_t need = 0;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        need += panel->group == group && panel->tab != dock_nothing ? natural_width(node, panel->tab) : 0;
    }
    return need;
}

static void announce(SdkNode node, const DockTitle *title) {
    uint32_t entry = sdk_a11y_row(node, title->tab, 0, sdk_role_text);
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, title->point, sdk_size(title->width, sdk_token(sdk_token_control_height)));
        sdk_a11y_row_text(entry, title_of(title->tab));
    }
}

static void underline(const DockTitle *title) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t thick = bar / dock_thin_parts;
    sdk_rect(sdk_point(sdk_left(title->point), sdk_top(title->point) + bar - thick), sdk_size(title->width, thick), sdk_box_button_primary);
}

static void paint_title(SdkNode node, const DockTitle *title) {
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t style = title->open ? sdk_style_strong : sdk_style_caption;
    uint32_t line = sdk_height(sdk_text_size(node, title_of(title->tab), style, 0));
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t inset = padding < title->width / dock_inset_parts ? padding : title->width / dock_inset_parts;
    uint32_t room = title->width - inset * dock_halves;
    SdkPoint start = sdk_point(sdk_left(title->point) + inset, sdk_top(title->point) + (bar > line ? (bar - line) / dock_halves : 0));
    sdk_text_draw_width(node, title_of(title->tab), start, style | sdk_text_one_line | room << sdk_text_width_shift);
    if (title->open) {
        underline(title);
    }
    announce(node, title);
}

static void paint_titles(SdkNode node, const DockLayout *layout, uint32_t group) {
    const DockNode *place = &layout->nodes[group];
    uint32_t width = sdk_width(place->size);
    uint32_t most = strip_need(node, layout, group) > width ? width / place->parts : width;
    DockTitle title = {.point = place->point};
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        if (panel->group == group && panel->tab != dock_nothing) {
            uint32_t wanted = natural_width(node, panel->tab);
            title.tab = panel->tab;
            title.width = wanted < most ? wanted : most;
            title.open = title.tab == dock_open_tab(layout, group);
            paint_title(node, &title);
            title.point = sdk_point(sdk_left(title.point) + title.width, sdk_top(title.point));
        }
    }
}

void dock_strip(SdkNode node, const DockLayout *layout, uint32_t group) {
    const DockNode *place = &layout->nodes[group];
    uint32_t bar = sdk_token(sdk_token_control_height);
    uint32_t thin = sdk_token(sdk_token_divider_thickness);
    if (sdk_height(place->size) >= bar) {
        SdkPoint line = sdk_point(sdk_left(place->point), sdk_top(place->point) + bar - thin);
        sdk_rect(line, sdk_size(sdk_width(place->size), thin), sdk_box_divider);
        paint_titles(node, layout, group);
    }
}
