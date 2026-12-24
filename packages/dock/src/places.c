#include "layout.h"

static uint32_t along(SdkSize size, bool row) {
    return row ? sdk_width(size) : sdk_height(size);
}

static SdkSize sized(uint32_t main, uint32_t cross, bool row) {
    return row ? sdk_size(main, cross) : sdk_size(cross, main);
}

uint32_t dock_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t dock_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static void join(DockNode *split, const DockNode *node) {
    bool row = split->kind == dock_row;
    uint32_t main = along(split->least, row) + along(node->least, row) + (split->parts > 0 ? dock_gap : 0);
    split->least = sized(main, dock_more(along(split->least, !row), along(node->least, !row)), row);
    split->shares = (split->shares + node->share) & dock_half_mask;
    split->parts++;
}

static void sum_least(DockLayout *layout) {
    for (uint32_t i = layout->node_count; i > 0; i--) {
        DockNode *node = &layout->nodes[i - 1];
        if (node->kind == dock_group && node->parts > 0) {
            uint32_t rows = dock_rows(dock_least_width, node->parts, layout->bar);
            node->least = sdk_size(dock_least_width, dock_more(dock_least_height, (rows + 1) * layout->bar));
        }
        if (i > 1 && node->parts > 0) {
            join(&layout->nodes[node->parent], node);
        }
    }
}

static uint32_t extent_of(DockNode *split, const DockNode *node, uint32_t room) {
    bool row = split->kind == dock_row;
    uint32_t pool = room - along(split->least, row);
    uint32_t before = pool * split->given / split->shares;
    split->given = (split->given + node->share) & dock_half_mask;
    return pool * split->given / split->shares - before + along(node->least, row);
}

static void place(DockNode *split, DockNode *node) {
    bool row = split->kind == dock_row;
    uint32_t room = along(split->size, row);
    uint32_t start = split->next;
    uint32_t extent = extent_of(split, node, room);
    split->next = (start + extent + dock_gap) & dock_half_mask;
    node->point = sdk_point(sdk_left(split->point) + (row ? start : 0), sdk_top(split->point) + (row ? 0 : start));
    node->size = sized(extent, along(split->size, !row), row);
}

static bool too_small(const DockLayout *layout, SdkSize size) {
    SdkSize least = layout->nodes[0].least;
    return sdk_width(size) < dock_stack_width || sdk_width(size) < sdk_width(least) || sdk_height(size) < sdk_height(least);
}

static void stack(DockLayout *layout, uint32_t tab) {
    uint32_t open = dock_current(layout, layout->opened != dock_nothing ? layout->opened : tab);
    DockNode *group = &layout->nodes[0];
    *group = (DockNode){0};
    group->share = dock_whole;
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        DockPanel *panel = &layout->panels[i];
        panel->group = 0;
        group->parts += panel->tab != dock_nothing ? 1 : 0;
        group->open = panel->tab == open ? i & dock_byte_mask : group->open;
    }
    layout->node_count = 1;
    layout->stacked = true;
}

void dock_arrange(DockLayout *layout, uint32_t tab, SdkPoint point, SdkSize size) {
    sum_least(layout);
    if (too_small(layout, size)) {
        stack(layout, tab);
        sum_least(layout);
    }
    layout->nodes[0].point = point;
    layout->nodes[0].size = size;
    for (uint32_t i = 1; i < layout->node_count; i++) {
        if (layout->nodes[i].parts > 0) {
            place(&layout->nodes[layout->nodes[i].parent], &layout->nodes[i]);
        }
    }
}

uint32_t dock_title_inset(uint32_t width, uint32_t text, uint32_t padding) {
    uint32_t beside = (width - dock_less(text, width)) / dock_halves;
    return dock_more(beside, dock_less(padding / dock_halves, width / dock_inset_parts));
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
