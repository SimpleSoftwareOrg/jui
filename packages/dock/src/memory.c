#include "parts.h"

uint32_t dock_known_tabs(SdkNode node) {
    return dock_less(sdk_option_count(node, dock_dock_tabs), dock_known_most);
}

uint32_t dock_part_of(SdkNode node, uint32_t tab) {
    return dock_more(sdk_text_hash(node, sdk_option(dock_dock_tabs, tab, sdk_option_value)), 1);
}

uint32_t dock_tab_of(SdkNode node, uint32_t part) {
    for (uint32_t tab = 0; tab < dock_known_tabs(node); tab++) {
        if (dock_part_of(node, tab) == part) {
            return tab;
        }
    }
    return dock_nothing;
}

uint32_t dock_mark_of(SdkNode node, const DockLayout *layout) {
    return dock_marked(layout, dock_tab_of(node, sdk_mark(node)), dock_tab_of(node, sdk_anchor(node)));
}

void dock_forget_gone(SdkNode node, const DockLayout *layout) {
    if (dock_group_with(layout, dock_tab_of(node, sdk_mark(node))) == dock_nothing) {
        sdk_set_mark(node, 0);
    }
    if (dock_group_with(layout, dock_tab_of(node, sdk_anchor(node))) == dock_nothing) {
        sdk_set_anchor(node, 0);
    }
}

uint32_t dock_state(SdkNode node, const DockLayout *layout) {
    DockKept kept;
    for (uint32_t i = 0; i < dock_kept_words; i++) {
        kept.words[i] = sdk_word(node, i);
    }
    uint32_t state = dock_recall(layout, &kept);
    uint32_t last = dock_tab_of(node, sdk_anchor(node));
    return state != 0 || last == dock_nothing ? state : 1u << last;
}

void dock_set_state(SdkNode node, const DockLayout *layout, uint32_t state) {
    DockKept kept = dock_keep(layout, state);
    uint32_t good = state | sdk_word(node, dock_first_key);
    for (uint32_t i = 0; i < dock_kept_words && good != 0; i++) {
        good = sdk_set_word(node, i, kept.words[i]);
    }
}
