#include "parts.h"

static const char open_word[] = "open ";

static const DockLayout *drawn(SdkNode node) {
    return dock_arranged(node, 0, sdk_child_size(node));
}

static uint32_t part_at(SdkNode node, SdkPoint point) {
    uint32_t tab = dock_tab_at(drawn(node), point);
    return tab != dock_nothing ? dock_part_of(node, tab) : 0;
}

static void put_name(SdkNode node, uint32_t tab) {
    uint32_t name = sdk_option(dock_dock_tabs, tab, sdk_option_value);
    for (uint32_t i = 0;; i++) {
        uint32_t byte = sdk_text_byte(node, name, i);
        if (byte == sdk_byte_end || sdk_scratch_put(byte) == 0) {
            return;
        }
    }
}

static void put_bytes(const uint8_t *bytes, uint32_t length) {
    sdk_scratch_clear();
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(bytes[i]);
    }
}

static bool tell_opened(SdkNode node, uint32_t tab) {
    SdkTextSpan before = dock_text_room();
    uint32_t length = dock_less(sdk_text_copy(node, dock_dock_change, &before), before.capacity);
    put_bytes((const uint8_t *)open_word, sizeof open_word - 1);
    put_name(node, tab);
    sdk_write_text(node, dock_dock_change, sdk_ref_scratch);
    if (sdk_action(node, dock_dock_action) != 0) {
        return true;
    }
    put_bytes(before.buffer, length);
    sdk_write_text(node, dock_dock_change, sdk_ref_scratch);
    return false;
}

static uint32_t open_tab(SdkNode node, uint32_t tab) {
    bool open = dock_group_of(drawn(node), tab) != dock_nothing;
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

static uint32_t move_mark(SdkNode node, bool back) {
    const DockLayout *layout = drawn(node);
    uint32_t next = dock_beside(layout, dock_mark_of(node, layout), back);
    if (next != dock_nothing) {
        sdk_set_mark(node, dock_part_of(node, next));
    }
    return 1;
}

static uint32_t key_pressed(SdkNode node, uint32_t key) {
    if (sdk_focused(node) == 0) {
        return 0;
    }
    switch (key) {
    case sdk_key_left: return move_mark(node, true);
    case sdk_key_right: return move_mark(node, false);
    case sdk_key_enter:
    case sdk_key_space: return open_tab(node, dock_mark_of(node, drawn(node)));
    default: return 0;
    }
}

uint32_t dock_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_part: return part_at(node, argument);
    case sdk_event_press: return dock_tab_of(node, sdk_pressed_part()) != dock_nothing ? 1 : 0;
    case sdk_event_release: return argument != 0 ? open_tab(node, dock_tab_of(node, sdk_pressed_part())) : 1;
    case sdk_event_key: return key_pressed(node, argument);
    default: return 0;
    }
}
