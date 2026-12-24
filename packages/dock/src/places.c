#include "layout.h"

static uint32_t along(SdkSize size, bool row) {
    return row ? sdk_width(size) : sdk_height(size);
}

static SdkSize sized(uint32_t main, uint32_t cross, bool row) {
    return row ? sdk_size(main, cross) : sdk_size(cross, main);
}

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t smaller(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static void join(DockNode *split, const DockNode *node) {
    bool row = split->kind == dock_row;
    uint32_t main = along(split->least, row) + along(node->least, row) + (split->parts > 0 ? dock_gap : 0);
    split->least = sized(main, larger(along(split->least, !row), along(node->least, !row)), row);
    split->shares = (split->shares + node->share) & dock_half_mask;
    split->parts++;
}

static void sum_least(DockLayout *layout) {
    for (uint32_t i = layout->node_count; i > 0; i--) {
        DockNode *node = &layout->nodes[i - 1];
        if (node->kind == dock_group && node->parts > 0) {
            node->least = sdk_size(dock_least_width, dock_least_height);
        }
        if (i > 1 && node->parts > 0) {
            join(&layout->nodes[node->parent], node);
        }
    }
}

static uint32_t extent_of(DockNode *split, const DockNode *node, uint32_t room) {
    bool row = split->kind == dock_row;
    uint32_t least = along(split->least, row);
    uint32_t gaps = dock_gap * (split->parts - 1u);
    bool fits = room >= least;
    uint32_t own = along(node->least, row);
    uint32_t pool = fits ? room - least : room - smaller(gaps, room);
    uint32_t whole = fits ? split->shares : least - gaps;
    uint32_t before = pool * split->given / whole;
    split->given += fits ? node->share : own;
    return pool * split->given / whole - before + (fits ? own : 0);
}

static void place(DockNode *split, DockNode *node) {
    bool row = split->kind == dock_row;
    uint32_t room = along(split->size, row);
    uint32_t start = smaller(split->next, room);
    uint32_t extent = extent_of(split, node, room);
    split->next = start + extent + dock_gap;
    node->point = sdk_point(sdk_left(split->point) + (row ? start : 0), sdk_top(split->point) + (row ? 0 : start));
    node->size = sized(extent, along(split->size, !row), row);
}

void dock_places(DockLayout *layout, SdkPoint point, SdkSize size) {
    sum_least(layout);
    layout->nodes[0].point = point;
    layout->nodes[0].size = size;
    for (uint32_t i = 1; i < layout->node_count; i++) {
        if (layout->nodes[i].parts > 0) {
            place(&layout->nodes[layout->nodes[i].parent], &layout->nodes[i]);
        }
    }
}

uint32_t dock_title_inset(uint32_t width, uint32_t text, uint32_t padding) {
    uint32_t beside = (width - smaller(text, width)) / dock_halves;
    return larger(beside, smaller(padding / dock_halves, width / dock_inset_parts));
}

uint32_t dock_open_tab(const DockLayout *layout, uint32_t group) {
    uint32_t tab = layout->panels[layout->nodes[group].open].tab;
    for (uint32_t i = 0; i < layout->panel_count && tab == dock_nothing; i++) {
        tab = layout->panels[i].group == group ? layout->panels[i].tab : tab;
    }
    return tab;
}

uint32_t dock_group_of(const DockLayout *layout, uint32_t tab) {
    for (uint32_t i = 0; i < layout->node_count; i++) {
        const DockNode *node = &layout->nodes[i];
        if (node->kind == dock_group && node->parts > 0 && dock_open_tab(layout, i) == tab) {
            return i;
        }
    }
    return dock_nothing;
}
