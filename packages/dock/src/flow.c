#include "layout.h"

typedef struct {
    uint32_t room;
    uint32_t most;
    uint32_t bar;
} Strip;

static bool stands_in(const DockPanel *panel, uint32_t group) {
    return panel->tab != dock_nothing && panel->group == group;
}

static uint32_t fitted(const DockPanel *panel, const Strip *strip) {
    return dock_less(dock_more(dock_less(panel->width, strip->most), strip->bar), strip->room);
}

static uint32_t wrap(DockLayout *layout, uint32_t group, const Strip *strip) {
    SdkPoint corner = layout->nodes[group].point;
    uint32_t across = 0;
    uint32_t down = 0;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        DockPanel *panel = &layout->panels[i];
        if (stands_in(panel, group)) {
            uint32_t width = fitted(panel, strip);
            bool full = across + width > strip->room;
            down += full ? strip->bar : 0;
            across = full ? 0 : across;
            panel->point = sdk_point(sdk_left(corner) + across, sdk_top(corner) + down);
            across += width;
        }
    }
    return dock_less(down + strip->bar, dock_half_mask);
}

uint32_t dock_rows(uint32_t room, uint32_t tabs, uint32_t bar) {
    uint32_t most_in_row = dock_more(room / dock_more(bar, 1), 1);
    return (tabs + most_in_row - 1) / most_in_row;
}

static uint32_t shared_width(uint32_t room, uint32_t tabs, uint32_t bar) {
    uint32_t rows = dock_rows(room, tabs, bar);
    return room / ((tabs + rows - 1) / rows);
}

void dock_flow(DockLayout *layout, uint32_t group) {
    uint32_t bar = layout->bar;
    DockNode *node = &layout->nodes[group];
    uint32_t room = sdk_width(node->size);
    Strip strip = {room, room, bar};
    node->strip = wrap(layout, group, &strip) & dock_half_mask;
    if (node->strip > bar && (!layout->stacked || node->strip * dock_halves > sdk_height(node->size))) {
        strip.most = shared_width(room, node->parts, bar);
        node->strip = wrap(layout, group, &strip) & dock_half_mask;
    }
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        DockPanel *panel = &layout->panels[i];
        if (stands_in(panel, group)) {
            panel->width = fitted(panel, &strip) & dock_half_mask;
        }
    }
}

uint32_t dock_strips_height(const DockLayout *layout) {
    uint32_t end = 0;
    for (uint32_t i = 0; i < layout->node_count; i++) {
        const DockNode *node = &layout->nodes[i];
        end = node->kind == dock_group && node->parts > 0 ? dock_more(end, sdk_top(node->point) + node->strip) : end;
    }
    return end - dock_less(sdk_top(layout->nodes[0].point), end);
}

uint32_t dock_tab_at(const DockLayout *layout, SdkPoint point) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        bool beside = sdk_left(point) < sdk_left(panel->point) || sdk_left(point) >= sdk_left(panel->point) + panel->width;
        bool above = sdk_top(point) < sdk_top(panel->point) || sdk_top(point) >= sdk_top(panel->point) + layout->bar;
        if (panel->tab != dock_nothing && !beside && !above) {
            return panel->tab;
        }
    }
    return dock_nothing;
}
