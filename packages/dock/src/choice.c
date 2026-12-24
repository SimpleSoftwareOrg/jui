#include "layout.h"

static uint32_t bit_of(uint32_t tab) {
    return tab < dock_known_most ? 1u << tab : 0;
}

static uint32_t tabs_in(const DockLayout *layout, uint32_t group) {
    uint32_t tabs = 0;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        tabs |= layout->panels[i].group == group ? bit_of(layout->panels[i].tab) : 0;
    }
    return tabs;
}

uint32_t dock_settle(DockLayout *layout, uint32_t state) {
    uint32_t before = state >> dock_known_most;
    uint32_t chosen = state & dock_half_mask;
    uint32_t held = 0;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        uint32_t own = bit_of(panel->tab);
        held |= own;
        if (before != 0 && (own & ~before) != 0 && layout->nodes[panel->group].open == i) {
            chosen &= ~tabs_in(layout, panel->group);
            layout->opened = panel->tab;
        }
    }
    return (chosen & held) | held << dock_known_most;
}

void dock_choose(DockLayout *layout, uint32_t state) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        if (panel->tab != dock_nothing && (state & tabs_in(layout, panel->group)) == bit_of(panel->tab)) {
            layout->nodes[panel->group].open = i & dock_byte_mask;
        }
    }
}

uint32_t dock_group_with(const DockLayout *layout, uint32_t tab) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        if (tab != dock_nothing && layout->panels[i].tab == tab) {
            return layout->panels[i].group;
        }
    }
    return dock_nothing;
}

uint32_t dock_pick(const DockLayout *layout, uint32_t state, uint32_t tab) {
    return (state & ~tabs_in(layout, dock_group_with(layout, tab))) | bit_of(tab);
}

uint32_t dock_current(const DockLayout *layout, uint32_t tab) {
    uint32_t group = dock_group_with(layout, tab);
    for (uint32_t i = 0; i < layout->panel_count && group == dock_nothing; i++) {
        group = layout->panels[i].tab != dock_nothing ? layout->panels[i].group : dock_nothing;
    }
    return group != dock_nothing ? dock_open_tab(layout, group) : dock_nothing;
}

uint32_t dock_marked(const DockLayout *layout, uint32_t mark, uint32_t opened) {
    return dock_group_with(layout, mark) != dock_nothing ? mark : dock_current(layout, opened);
}

uint32_t dock_beside(const DockLayout *layout, uint32_t tab, bool back) {
    uint32_t last = dock_nothing;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        uint32_t next = layout->panels[i].tab;
        if (next != dock_nothing && back && next == tab) {
            return last;
        }
        if (next != dock_nothing && !back && last == tab) {
            return next;
        }
        last = next != dock_nothing ? next : last;
    }
    return dock_nothing;
}
