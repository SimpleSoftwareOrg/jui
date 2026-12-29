#include "parts.h"

static uint32_t part_at(SdkNode node, SdkPoint point) {
    const DockLayout *layout = dock_drawn(node);
    uint32_t place = dock_place_at(layout, point);
    place = place == dock_nothing ? dock_bar_at(layout, point, dock_bar_reach) : place;
    return place != dock_nothing ? dock_part_of(node, place) : 0;
}

static bool tell_opened(SdkNode node, uint32_t tab) {
    sdk_scratch_clear();
    dock_put("open ", 0);
    dock_put_slot(node, sdk_option(dock_dock_tabs, tab, sdk_option_value));
    return dock_tell(node);
}

static uint32_t open_tab(SdkNode node, uint32_t tab) {
    bool open = dock_group_of(dock_drawn(node), tab) != dock_nothing;
    if (dock_group_with(dock_settled(node), tab) == dock_nothing) {
        return 1;
    }
    if (open || tell_opened(node, tab)) {
        (void)dock_settled(node);
        dock_open(node, tab);
        sdk_set_anchor(node, dock_part_of(node, tab));
        sdk_set_mark(node, 0);
    }
    return 1;
}

static uint32_t move_mark(SdkNode node, uint32_t mark, bool back, bool far) {
    const DockLayout *layout = dock_drawn(node);
    uint32_t next = dock_beside(layout, mark, back);
    uint32_t last = next;
    while (far && next != dock_nothing) {
        last = next;
        next = dock_beside(layout, next, back);
    }
    if (last != dock_nothing) {
        sdk_set_mark(node, dock_part_of(node, last));
    }
    return dock_is_bar(mark) ? 0 : 1;
}

static uint32_t turn(SdkNode node, uint32_t mark, bool back) {
    const DockLayout *layout = dock_drawn(node);
    uint32_t bar = dock_bar_beside(layout, mark, back);
    if (bar == 0 && !dock_is_bar(mark)) {
        return 0;
    }
    sdk_set_mark(node, bar != 0 ? dock_part_of(node, dock_bar_place(layout, bar)) : 0);
    return 1;
}

static uint32_t arrow(SdkNode node, uint32_t mark, uint32_t key) {
    if (key == sdk_key_left || key == sdk_key_right) {
        return dock_is_bar(mark) ? dock_step(node, mark, key == sdk_key_left) : move_mark(node, mark, key == sdk_key_left, false);
    }
    bool upright = key == sdk_key_up || key == sdk_key_down;
    return upright && dock_is_bar(mark) ? dock_step(node, mark, key == sdk_key_up) : 0;
}

static uint32_t key_pressed(SdkNode node, uint32_t key) {
    if (sdk_focused(node) == 0) {
        return 0;
    }
    const DockLayout *layout = dock_drawn(node);
    uint32_t mark = dock_mark_of(node, layout);
    switch (key) {
    case sdk_key_escape: return layout->phase == dock_drags ? dock_drop(node, false) : 0;
    case sdk_key_page_up:
    case sdk_key_page_down: return turn(node, mark, key == sdk_key_page_up);
    case sdk_key_home:
    case sdk_key_end: return move_mark(node, mark, key == sdk_key_home, true);
    case sdk_key_enter:
    case sdk_key_space: return open_tab(node, mark);
    default: return arrow(node, mark, key);
    }
}

static uint32_t pressed(SdkNode node, SdkPoint point) {
    uint32_t place = dock_place_of(node, sdk_pressed_part());
    if (place < dock_known_most) {
        return 1;
    }
    bool mouse = sdk_hover_point(node) != sdk_hover_none;
    if (place == dock_nothing || (mouse && dock_bar_at(dock_drawn(node), point, 0) != place)) {
        sdk_focus_move(sdk_child(node, 0));
        return 0;
    }
    return dock_take(node, place, point);
}

static uint32_t released(SdkNode node, bool inside) {
    uint32_t place = dock_place_of(node, sdk_pressed_part());
    if (dock_is_bar(place)) {
        return dock_drop(node, inside);
    }
    return inside ? open_tab(node, place) : 1;
}

uint32_t dock_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_part: return part_at(node, argument);
    case sdk_event_press: return pressed(node, argument);
    case sdk_event_drag: return dock_pull(node, argument);
    case sdk_event_release: return released(node, argument != 0);
    case sdk_event_key: return key_pressed(node, argument);
    default: return 0;
    }
}
