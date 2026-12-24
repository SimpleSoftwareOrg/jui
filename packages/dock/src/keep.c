#include "layout.h"

static uint32_t tab_with(const DockLayout *layout, uint32_t key) {
    for (uint32_t tab = 0; tab < layout->known; tab++) {
        if (layout->keys[tab] == key) {
            return tab;
        }
    }
    return dock_nothing;
}

uint32_t dock_recall(const DockLayout *layout, const DockKept *kept) {
    uint32_t state = 0;
    for (uint32_t i = 0; i < dock_known_most; i++) {
        uint32_t tab = tab_with(layout, kept->words[dock_first_key + i]);
        if (tab != dock_nothing) {
            state |= (kept->words[0] >> i & 1) << tab | 1u << dock_known_most << tab;
        }
    }
    return state;
}

DockKept dock_keep(const DockLayout *layout, uint32_t state) {
    DockKept kept = {{0}};
    uint32_t count = 0;
    for (uint32_t tab = 0; tab < layout->known; tab++) {
        uint32_t opened = state >> tab & 1;
        if (opened != 0 || (state >> dock_known_most >> tab & 1) != 0) {
            kept.words[0] |= opened << count;
            kept.words[dock_first_key + count] = layout->keys[tab];
            count++;
        }
    }
    return kept;
}
