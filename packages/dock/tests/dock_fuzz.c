#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "kit.h"

enum {
    text_room = dock_text_most + 64,
    edit_bytes = 3,
    cut_most = 6
};

static const char opening[] = "row(600:tabs(a,b*),400:column(500:tabs(c),500:tabs(d)))";
static const char *const pieces[] = {"row(500:", "column(500:", "),500:", ",500:", "tabs(", ")", ",", "*", "a", "e", "1", "0", "_", ""};
static DockLayout layout;
static char text[text_room];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t edited(uint32_t length, const uint8_t *data) {
    const char *piece = pieces[data[1] % (sizeof pieces / sizeof pieces[0])];
    uint32_t place = data[0] % (length + 1);
    uint32_t added = (uint32_t)strlen(piece);
    uint32_t cut = data[2] % cut_most;
    cut = cut > length - place ? length - place : cut;
    if (length - cut + added > text_room) {
        return length;
    }
    memmove(text + place + added, text + place + cut, length - place - cut);
    memcpy(text + place, piece, added);
    return length - cut + added;
}

static bool kept_well(uint32_t settled) {
    DockKept kept = dock_keep(&layout, settled);
    return dock_recall(&layout, &kept) == settled;
}

static bool chosen_well(uint32_t state) {
    uint32_t settled = dock_settle(&layout, state);
    uint32_t held = settled >> dock_known_most;
    dock_choose(&layout, settled);
    for (uint32_t i = 0; i < layout.panel_count; i++) {
        uint32_t tab = layout.panels[i].tab;
        uint32_t picked = tab != dock_nothing ? dock_pick(&layout, settled, tab) : settled;
        if (tab != dock_nothing && ((held >> tab & 1) == 0 || (picked >> tab & 1) == 0 || dock_settle(&layout, picked) != picked)) {
            return false;
        }
    }
    return (settled & dock_half_mask & ~held) == 0 && kept_well(settled);
}

static bool marked_well(uint32_t mark, uint32_t opened) {
    uint32_t marked = dock_marked(&layout, mark, opened);
    bool none = dock_current(&layout, dock_nothing) == dock_nothing;
    bool there = dock_group_with(&layout, marked) != dock_nothing || dock_bar_of(&layout, marked) != 0;
    return none ? marked == dock_nothing : there;
}

static bool bars_well(void) {
    uint32_t last = 0;
    for (uint32_t bar = 1; bar < layout.node_count; bar++) {
        if (dock_before(&layout, bar) == 0) {
            continue;
        }
        uint32_t number = dock_bar_number(&layout, bar);
        uint32_t share = dock_share_at(&layout, bar, dock_along(dock_bar_spot(&layout, bar, 0).point, dock_bar_row(&layout, bar)));
        bool between = share >= dock_share_least && share <= dock_share_most;
        if (!between || number <= last || number >= dock_groups_most || dock_bar_of(&layout, dock_bar_place(&layout, bar)) != bar) {
            return false;
        }
        last = number;
    }
    return true;
}

static bool flows_well(void) {
    for (uint32_t i = 0; i < layout.node_count; i++) {
        if (layout.nodes[i].kind == dock_group && layout.nodes[i].parts > 0) {
            dock_flow(&layout, i);
        }
    }
    for (uint32_t i = 0; i < layout.panel_count; i++) {
        const DockPanel *panel = &layout.panels[i];
        bool shown = panel->tab != dock_nothing && panel->width > 0;
        if (shown && (!kit_in_group(&layout, panel) || dock_tab_at(&layout, panel->point) != panel->tab)) {
            return false;
        }
    }
    return true;
}

static bool placed_well(void) {
    return kit_inside(&layout) && kit_apart(&layout) && (layout.stacked || kit_least(&layout));
}

static void judge(uint32_t length, uint32_t seed) {
    SdkSize size = sdk_size(seed % 4096, seed / 4096 % 4096);
    if (!kit_read(&layout, text, length)) {
        dock_one_group(&layout, seed % (dock_known_most * 2));
    }
    kit_know_all(&layout, seed >> 8);
    for (uint32_t i = 0; i < layout.panel_count; i++) {
        layout.panels[i].width = seed >> i & 1023;
    }
    layout.bar = 1 + seed % 128;
    kit_keys(&layout, dock_known_most, seed);
    bool chosen = chosen_well(seed * 31);
    layout.phase = seed >> 3 & dock_asks;
    layout.beside = seed >> 5 & (dock_known_most - 1);
    layout.held = dock_bar_flag + seed % dock_known_most;
    layout.held_share = dock_share_least + seed % (dock_share_most - dock_share_least + 1);
    dock_arrange(&layout, seed % dock_known_most, sdk_point(seed % 7, seed % 5), size);
    if (!chosen || !placed_well() || !marked_well(seed >> 4 & 31, seed % dock_known_most) || !flows_well() || !bars_well()) {
        __builtin_trap();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t length = size < text_room ? (uint32_t)size : text_room;
    uint32_t seed = length;
    memcpy(text, data, length);
    judge(length, seed * 2654435761u);
    length = sizeof opening - 1;
    memcpy(text, opening, length);
    for (size_t place = 0; place + edit_bytes <= size; place += edit_bytes) {
        length = edited(length, data + place);
        seed = seed * 31 + data[place] * 65537u + data[place + 1] * 257u + data[place + 2];
        judge(length, seed);
    }
    return 0;
}
