#ifndef JUI_PACKAGES_DOCK_SRC_LAYOUT_H
#define JUI_PACKAGES_DOCK_SRC_LAYOUT_H

#include <stdbool.h>

#include "core/sdk/sdk.h"

enum {
    dock_text_most = 512,
    dock_name_most = 24,
    dock_panels_most = 12,
    dock_groups_most = 8,
    dock_splits_most = 7,
    dock_nodes_most = dock_groups_most + dock_splits_most,
    dock_depth_most = 4,
    dock_tabs_most = 8,
    dock_whole = 1000,
    dock_known_most = 16,
    dock_nothing = 255,
    dock_byte_mask = 255,
    dock_half_mask = 65535,
    dock_least_width = 200,
    dock_least_height = 120,
    dock_gap = 12,
    dock_halves = 2,
    dock_inset_parts = 8
};

typedef enum {
    dock_group,
    dock_row,
    dock_column
} DockKind;

typedef struct {
    uint16_t share;
    uint16_t shares;
    uint8_t kind;
    uint8_t parent;
    uint8_t open;
    uint8_t parts;
    SdkSize least;
    SdkPoint point;
    SdkSize size;
    uint32_t given;
    uint32_t next;
} DockNode;

typedef struct {
    uint16_t name;
    uint8_t length;
    uint8_t group;
    uint8_t tab;
} DockPanel;

typedef struct {
    uint8_t text[dock_text_most];
    DockNode nodes[dock_nodes_most];
    DockPanel panels[dock_known_most];
    uint8_t node_count;
    uint8_t panel_count;
} DockLayout;

bool dock_read(DockLayout *layout, uint32_t length);
void dock_one_group(DockLayout *layout, uint32_t tabs);
void dock_know(DockLayout *layout, uint32_t tab, const uint8_t *name, uint32_t length);
uint32_t dock_open_tab(const DockLayout *layout, uint32_t group);
uint32_t dock_group_of(const DockLayout *layout, uint32_t tab);
void dock_places(DockLayout *layout, SdkPoint point, SdkSize size);
uint32_t dock_title_inset(uint32_t width, uint32_t text, uint32_t padding);

#endif
