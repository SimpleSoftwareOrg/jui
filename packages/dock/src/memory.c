#include "parts.h"

enum {
    word_of_dock,
    word_of_mark,
    anchor_of_mark,
    mark_of_mark
};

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

void dock_forget_gone(SdkNode node) {
    if (dock_tab_of(node, sdk_mark(node)) == dock_nothing) {
        sdk_set_mark(node, 0);
    }
    if (dock_tab_of(node, sdk_anchor(node)) == dock_nothing) {
        sdk_set_anchor(node, 0);
    }
}

static SdkNode second_place(SdkNode node) {
    SdkNode mark = sdk_child(node, 0);
    return sdk_kind(mark) == dock_dock_mark ? mark : sdk_node_none;
}

uint32_t dock_state(SdkNode node, const DockLayout *layout) {
    SdkNode mark = second_place(node);
    DockKept kept = {{0}};
    kept.words[word_of_dock] = sdk_state(node);
    kept.words[word_of_mark] = sdk_state(mark);
    kept.words[anchor_of_mark] = sdk_anchor(mark);
    kept.words[mark_of_mark] = sdk_mark(mark);
    return dock_recall(layout, &kept);
}

void dock_set_state(SdkNode node, const DockLayout *layout, uint32_t state) {
    SdkNode mark = second_place(node);
    DockKept kept = dock_keep(layout, state);
    sdk_set_state(node, kept.words[word_of_dock]);
    sdk_set_state(mark, kept.words[word_of_mark]);
    sdk_set_anchor(mark, kept.words[anchor_of_mark]);
    sdk_set_mark(mark, kept.words[mark_of_mark]);
}
