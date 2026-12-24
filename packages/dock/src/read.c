#include "layout.h"

#include <string.h>

enum {
    share_digits = 3,
    decimal = 10
};

typedef struct {
    DockLayout *layout;
    uint32_t length;
    uint32_t place;
    uint32_t split;
    uint32_t depth;
    uint32_t groups;
} Reader;

static uint32_t next_byte(const Reader *reader) {
    return reader->place < reader->length ? reader->layout->text[reader->place] : 0;
}

static bool took(Reader *reader, const char *word) {
    uint32_t start = reader->place;
    for (uint32_t i = 0; word[i] != 0; i++) {
        if (next_byte(reader) != (uint8_t)word[i]) {
            reader->place = start;
            return false;
        }
        reader->place++;
    }
    return true;
}

static bool is_digit(uint32_t byte) {
    return byte >= '0' && byte <= '9';
}

static bool in_name(uint32_t byte, uint32_t index) {
    return (byte >= 'a' && byte <= 'z') || (index > 0 && (is_digit(byte) || byte == '_'));
}

static bool stands_before(const DockLayout *layout, const DockPanel *panel) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        const DockPanel *other = &layout->panels[i];
        if (other->length == panel->length && memcmp(&layout->text[other->name], &layout->text[panel->name], panel->length) == 0) {
            return true;
        }
    }
    return false;
}

static bool read_name(Reader *reader, uint32_t group) {
    DockLayout *layout = reader->layout;
    uint32_t start = reader->place;
    while (in_name(next_byte(reader), reader->place - start)) {
        reader->place++;
    }
    uint32_t length = reader->place - start;
    if (length == 0 || length > dock_name_most || layout->panel_count == dock_panels_most) {
        return false;
    }
    DockPanel panel = {.name = start & dock_half_mask, .length = length & dock_byte_mask, .group = group & dock_byte_mask, .tab = dock_nothing};
    if (stands_before(layout, &panel)) {
        return false;
    }
    layout->panels[layout->panel_count] = panel;
    layout->panel_count++;
    return true;
}

static bool read_star(Reader *reader, DockNode *group, uint32_t first) {
    uint32_t last = reader->layout->panel_count - 1u;
    if (!took(reader, "*")) {
        return true;
    }
    if (last == first || group->open != first) {
        return false;
    }
    group->open = last & dock_byte_mask;
    return true;
}

static bool read_group(Reader *reader, uint32_t node) {
    DockLayout *layout = reader->layout;
    uint32_t first = layout->panel_count;
    layout->nodes[node].open = first & dock_byte_mask;
    reader->groups++;
    do {
        if (layout->panel_count - first == dock_tabs_most || !read_name(reader, node) || !read_star(reader, &layout->nodes[node], first)) {
            return false;
        }
    } while (took(reader, ","));
    return took(reader, ")");
}

static uint32_t read_share(Reader *reader) {
    uint32_t share = 0;
    if (reader->depth == 0) {
        return dock_whole;
    }
    for (uint32_t i = 0; i < share_digits && is_digit(next_byte(reader)) && (i == 0 || share > 0); i++) {
        share = share * decimal + next_byte(reader) - '0';
        reader->place++;
    }
    return took(reader, ":") ? share : 0;
}

static bool open_split(Reader *reader, uint32_t node) {
    const DockNode *nodes = reader->layout->nodes;
    if (reader->depth == dock_depth_most || (node > 0 && nodes[reader->split].kind == nodes[node].kind)) {
        return false;
    }
    reader->split = node;
    reader->depth++;
    return true;
}

static bool close_splits(Reader *reader) {
    while (reader->depth > 0 && took(reader, ")")) {
        reader->split = reader->layout->nodes[reader->split].parent;
        reader->depth--;
    }
    return reader->depth == 0 || took(reader, ",");
}

static uint32_t read_kind(Reader *reader) {
    if (took(reader, "row(")) {
        return dock_row;
    }
    if (took(reader, "column(")) {
        return dock_column;
    }
    return took(reader, "tabs(") ? dock_group : dock_nothing;
}

static bool room_for(const Reader *reader, uint32_t kind) {
    uint32_t splits = reader->layout->node_count - reader->groups;
    return kind == dock_group ? reader->groups < dock_groups_most : kind != dock_nothing && splits < dock_splits_most;
}

static bool read_part(Reader *reader) {
    DockLayout *layout = reader->layout;
    uint32_t node = layout->node_count;
    uint32_t share = read_share(reader);
    uint32_t kind = read_kind(reader);
    if (share == 0 || !room_for(reader, kind)) {
        return false;
    }
    layout->nodes[node].share = share & dock_half_mask;
    layout->nodes[node].kind = kind & dock_byte_mask;
    layout->nodes[node].parent = reader->split & dock_byte_mask;
    layout->node_count++;
    if (kind != dock_group) {
        return open_split(reader, node);
    }
    return read_group(reader, node) && close_splits(reader);
}

static bool split_is_whole(const DockLayout *layout, uint32_t split) {
    uint32_t parts = 0;
    uint32_t sum = 0;
    for (uint32_t i = split + 1; i < layout->node_count; i++) {
        bool inside = layout->nodes[i].parent == split;
        parts += inside ? 1 : 0;
        sum += inside ? layout->nodes[i].share : 0;
    }
    return parts > 1 && sum == dock_whole;
}

static bool splits_are_whole(const DockLayout *layout) {
    for (uint32_t i = 0; i < layout->node_count; i++) {
        if (layout->nodes[i].kind != dock_group && !split_is_whole(layout, i)) {
            return false;
        }
    }
    return true;
}

static void clear(DockLayout *layout) {
    memset(layout->nodes, 0, sizeof layout->nodes);
    layout->node_count = 0;
    layout->panel_count = 0;
    layout->opened = dock_nothing;
    layout->stacked = false;
}

bool dock_read(DockLayout *layout, uint32_t length) {
    Reader reader = {.layout = layout, .length = length};
    clear(layout);
    bool good = length <= dock_text_most && read_part(&reader);
    while (good && reader.depth > 0) {
        good = read_part(&reader);
    }
    return good && reader.place == length && splits_are_whole(layout);
}

void dock_one_group(DockLayout *layout, uint32_t tabs) {
    uint32_t count = tabs < dock_known_most ? tabs : dock_known_most;
    clear(layout);
    layout->node_count = 1;
    layout->nodes[0].share = dock_whole;
    layout->nodes[0].parts = count & dock_byte_mask;
    layout->panel_count = count & dock_byte_mask;
    for (uint32_t i = 0; i < count; i++) {
        layout->panels[i] = (DockPanel){.tab = i & dock_byte_mask};
    }
}

void dock_know(DockLayout *layout, uint32_t tab, const uint8_t *name, uint32_t length) {
    for (uint32_t i = 0; i < layout->panel_count; i++) {
        DockPanel *panel = &layout->panels[i];
        if (panel->tab == dock_nothing && panel->length == length && memcmp(&layout->text[panel->name], name, length) == 0) {
            panel->tab = tab & dock_byte_mask;
            layout->nodes[panel->group].parts++;
        }
    }
}
