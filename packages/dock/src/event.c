#include "parts.h"

static uint32_t part_at(SdkNode node, SdkPoint point) {
    uint32_t tab = dock_tab_at(dock_arranged(node, 0, sdk_child_size(node)), point);
    return tab != dock_nothing ? dock_part_of(node, tab) : 0;
}

static uint32_t open_tab(SdkNode node, uint32_t tab) {
    const DockLayout *layout = dock_settled(node);
    if (dock_group_with(layout, tab) != dock_nothing) {
        sdk_set_state(node, dock_pick(layout, sdk_state(node), tab));
        sdk_set_mark(node, dock_part_of(node, tab));
    }
    return 1;
}

static uint32_t arrow_key(SdkNode node, uint32_t key) {
    if (sdk_focused(node) == 0 || (key != sdk_key_left && key != sdk_key_right)) {
        return 0;
    }
    const DockLayout *layout = dock_settled(node);
    uint32_t current = dock_current(layout, dock_tab_of(node, sdk_mark(node)));
    return open_tab(node, dock_beside(layout, current, key == sdk_key_left));
}

uint32_t dock_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_part: return part_at(node, argument);
    case sdk_event_press: return dock_tab_of(node, sdk_pressed_part()) != dock_nothing ? 1 : 0;
    case sdk_event_release: return argument != 0 ? open_tab(node, dock_tab_of(node, sdk_pressed_part())) : 1;
    case sdk_event_key: return arrow_key(node, argument);
    default: return 0;
    }
}
