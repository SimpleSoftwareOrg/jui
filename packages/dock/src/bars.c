#include "layout.h"

bool dock_is_bar(uint32_t place) {
    return place / dock_known_most == 1;
}

uint32_t dock_first_tab(const DockLayout *layout, uint32_t node) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        if (layout->panels[i].group >= node && layout->panels[i].tab != dock_nothing) {
            return layout->panels[i].tab;
        }
    }
    return dock_nothing;
}

uint32_t dock_before(const DockLayout *layout, uint32_t node) {
    const DockNode *nodes = layout->nodes;
    uint32_t before = node;
    do {
        before -= before > 0 ? 1 : 0;
    } while (before > 0 && nodes[before].parent != nodes[node].parent);
    return nodes[node].parts > 0 && nodes[before].parts > 0 ? before : 0;
}

uint32_t dock_bar_place(const DockLayout *layout, uint32_t bar) {
    return dock_first_tab(layout, bar) | dock_bar_flag;
}

uint32_t dock_bar_number(const DockLayout *layout, uint32_t bar) {
    uint32_t number = 0;
    for (uint32_t i = 0; i < bar; i++) {
        number += layout->nodes[i].kind == dock_group ? 1 : 0;
    }
    return number;
}

uint32_t dock_bar_of(const DockLayout *layout, uint32_t place) {
    uint32_t bar = layout->node_count;
    while (bar > 0) {
        bar--;
        if (dock_before(layout, bar) != 0 && dock_bar_place(layout, bar) == place) {
            break;
        }
    }
    return bar;
}

uint32_t dock_bar_beside(const DockLayout *layout, uint32_t place, bool back) {
    uint32_t bar = dock_bar_of(layout, place);
    do {
        bar = (bar + (back ? layout->node_count - 1 : 1)) % layout->node_count;
    } while (bar != 0 && dock_before(layout, bar) == 0);
    return bar;
}

bool dock_bar_row(const DockLayout *layout, uint32_t bar) {
    return layout->nodes[layout->nodes[bar].parent].kind == dock_row;
}

DockSpot dock_bar_spot(const DockLayout *layout, uint32_t bar, uint32_t reach) {
    bool row = dock_bar_row(layout, bar);
    const DockNode *after = &layout->nodes[bar];
    return (DockSpot){after->point - dock_sized(dock_gap + reach, 0, row),
                      dock_sized(dock_gap + reach * dock_halves, dock_along(after->size, !row), row)};
}

uint32_t dock_bar_start(const DockLayout *layout, uint32_t bar) {
    return dock_along(layout->nodes[bar].point, dock_bar_row(layout, bar)) - dock_gap;
}

uint32_t dock_bar_at(const DockLayout *layout, SdkPoint point, uint32_t reach) {
    for (uint32_t bar = 1; bar < layout->node_count; bar++) {
        DockSpot spot = dock_bar_spot(layout, bar, reach);
        if (dock_before(layout, bar) != 0 && dock_inside(point, spot.point, spot.size)) {
            return dock_bar_place(layout, bar);
        }
    }
    return dock_nothing;
}

uint32_t dock_place_at(const DockLayout *layout, SdkPoint point) {
    uint32_t tab = dock_tab_at(layout, point);
    return tab != dock_nothing ? tab : dock_bar_at(layout, point, 0);
}

static uint32_t thousandths(uint32_t part, uint32_t whole) {
    return (part * dock_whole + whole - 1) / whole;
}

static uint32_t kept_share(uint32_t part, uint32_t whole) {
    return dock_less(dock_more(thousandths(part, whole), dock_share_least), dock_share_most);
}

uint32_t dock_bar_share(const DockLayout *layout, uint32_t bar) {
    uint32_t first = layout->nodes[dock_before(layout, bar)].share;
    return thousandths(first, first + layout->nodes[bar].share);
}

uint32_t dock_share_beside(const DockLayout *layout, uint32_t bar, bool back) {
    uint32_t first = layout->nodes[dock_before(layout, bar)].share;
    uint32_t both = first + layout->nodes[bar].share;
    uint32_t step = dock_more((both + dock_steps / dock_halves) / dock_steps, 1);
    return kept_share(back ? first - dock_less(step, first) : first + step, both);
}

uint32_t dock_share_at(const DockLayout *layout, uint32_t bar, uint32_t start) {
    bool row = dock_bar_row(layout, bar);
    if (start == dock_bar_start(layout, bar)) {
        return dock_bar_share(layout, bar);
    }
    const DockNode *first = &layout->nodes[dock_before(layout, bar)];
    const DockNode *second = &layout->nodes[bar];
    uint32_t room = dock_along(first->size + second->size - first->least - second->least, row);
    uint32_t edge = dock_along(first->point + first->least, row);
    return room > 0 ? kept_share(dock_less(start - dock_less(edge, start), room), room) : kept_share(dock_bar_share(layout, bar), dock_whole);
}

void dock_hold_bar(DockLayout *layout) {
    uint32_t bar = dock_bar_of(layout, layout->held);
    uint32_t before = dock_before(layout, bar);
    if (before == 0 || (layout->phase == dock_drags && dock_first_tab(layout, before) != layout->beside)) {
        layout->held = dock_nothing;
        return;
    }
    DockNode *first = &layout->nodes[before];
    uint32_t both = first->share + layout->nodes[bar].share;
    uint32_t share = dock_more(both * layout->held_share / dock_whole, 1);
    layout->moved = share != first->share;
    first->share = share;
    layout->nodes[bar].share = both - share;
}
