#include "layout.h"
#include "rt/conv.h"

uint32_t dock_settle(DockLayout *layout, uint32_t state) {
    uint32_t before = state >> dock_known_most;
    uint32_t chosen = state & dock_half_mask;
    uint32_t held = 0;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        uint32_t own = dock_bit_of(panel->tab);
        held |= own;
        if (before != 0 && (own & ~before) != 0 && layout->nodes[panel->group].open == i) {
            chosen &= ~dock_tabs_in(layout, panel->group);
            layout->opened = panel->tab;
        }
    }
    return (chosen & held) | held << dock_known_most;
}

void dock_choose(DockLayout *layout, uint32_t state) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *panel = &layout->panels[i];
        if (panel->tab != dock_nothing && (state & dock_tabs_in(layout, panel->group)) == dock_bit_of(panel->tab)) {
            layout->nodes[panel->group].open = conv_low_u8(i);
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
    return (state & ~dock_tabs_in(layout, dock_group_with(layout, tab))) | dock_bit_of(tab);
}

uint32_t dock_current(const DockLayout *layout, uint32_t tab) {
    uint32_t group = dock_group_with(layout, tab);
    group = group != dock_nothing ? group : dock_group_with(layout, dock_first_tab(layout, 0));
    return group != dock_nothing ? dock_open_tab(layout, group) : dock_nothing;
}

bool dock_stands(const DockLayout *layout, uint32_t place) {
    return dock_bar_of(layout, place) != 0 || dock_group_with(layout, place) != dock_nothing;
}

uint32_t dock_marked(const DockLayout *layout, uint32_t mark, uint32_t opened) {
    return dock_stands(layout, mark) ? mark : dock_current(layout, opened);
}

uint32_t dock_beside(const DockLayout *layout, uint32_t tab, bool back) {
    uint32_t last = dock_nothing;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        uint32_t next = layout->panels[i].tab;
        if (next != dock_nothing) {
            if ((back ? next : last) == tab) {
                return back ? last : next;
            }
            last = next;
        }
    }
    return dock_nothing;
}
