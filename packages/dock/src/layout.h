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
    dock_first_key = 1,
    dock_kept_words = dock_known_most + dock_first_key,
    dock_nothing = 255,
    dock_byte_mask = 255,
    dock_half_mask = 65535,
    dock_least_width = 200,
    dock_least_height = 120,
    dock_gap = 12,
    dock_halves = 2,
    dock_inset_parts = 8,
    dock_stack_width = 600,
    dock_bar_flag = dock_known_most,
    dock_bar_reach = 16,
    dock_share_least = 50,
    dock_share_most = 950,
    dock_steps = 20
};

typedef enum {
    dock_group,
    dock_row,
    dock_column
} DockKind;

typedef enum {
    dock_rests,
    dock_drags,
    dock_asks,
    dock_unheard
} DockPhase;

typedef struct {
    uint32_t share;
    uint32_t shares;
    uint8_t kind;
    uint8_t parent;
    uint8_t open;
    uint8_t parts;
    SdkSize least;
    SdkPoint point;
    SdkSize size;
    uint32_t given;
    uint32_t next;
    uint32_t strip;
} DockNode;

typedef struct {
    uint16_t name;
    uint16_t width;
    uint8_t length;
    uint8_t group;
    uint8_t tab;
    SdkPoint point;
} DockPanel;

typedef struct {
    SdkPoint point;
    SdkSize size;
} DockSpot;

typedef struct {
    uint8_t text[dock_text_most];
    DockNode nodes[dock_nodes_most];
    DockPanel panels[dock_known_most];
    uint32_t keys[dock_known_most];
    uint32_t note;
    uint32_t waited;
    uint32_t held_share;
    uint32_t phase;
    uint32_t node_count;
    uint32_t panel_count;
    uint32_t opened;
    uint32_t held;
    uint32_t beside;
    uint16_t bar;
    uint8_t known;
    bool stacked;
    bool moved;
} DockLayout;

typedef struct {
    uint32_t words[dock_kept_words];
} DockKept;

__attribute__((warn_unused_result)) uint32_t dock_less(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t dock_more(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) bool dock_read(DockLayout *layout, uint32_t length);
void dock_one_group(DockLayout *layout, uint32_t tabs);
void dock_know(DockLayout *layout, uint32_t tab, const uint8_t *name, uint32_t length);
__attribute__((warn_unused_result)) uint32_t dock_bit_of(uint32_t tab);
__attribute__((warn_unused_result)) uint32_t dock_tabs_in(const DockLayout *layout, uint32_t group);
__attribute__((warn_unused_result)) uint32_t dock_open_tab(const DockLayout *layout, uint32_t group);
__attribute__((warn_unused_result)) uint32_t dock_group_of(const DockLayout *layout, uint32_t tab);
__attribute__((warn_unused_result)) uint32_t dock_group_with(const DockLayout *layout, uint32_t tab);
__attribute__((warn_unused_result)) uint32_t dock_current(const DockLayout *layout, uint32_t tab);
__attribute__((warn_unused_result)) bool dock_is_bar(uint32_t place);
__attribute__((warn_unused_result)) bool dock_stands(const DockLayout *layout, uint32_t place);
__attribute__((warn_unused_result)) uint32_t dock_marked(const DockLayout *layout, uint32_t mark, uint32_t opened);
__attribute__((warn_unused_result)) uint32_t dock_beside(const DockLayout *layout, uint32_t tab, bool back);
__attribute__((warn_unused_result)) uint32_t dock_recall(const DockLayout *layout, const DockKept *kept);
__attribute__((warn_unused_result)) DockKept dock_keep(const DockLayout *layout, uint32_t state);
__attribute__((warn_unused_result)) uint32_t dock_settle(DockLayout *layout, uint32_t state);
void dock_choose(DockLayout *layout, uint32_t state);
__attribute__((warn_unused_result)) uint32_t dock_pick(const DockLayout *layout, uint32_t state, uint32_t tab);
void dock_arrange(DockLayout *layout, uint32_t tab, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t dock_rows(uint32_t room, uint32_t tabs, uint32_t bar);
void dock_flow(DockLayout *layout, uint32_t group);
__attribute__((warn_unused_result)) uint32_t dock_strips_height(const DockLayout *layout);
__attribute__((warn_unused_result)) bool dock_inside(SdkPoint point, SdkPoint corner, SdkSize size);
__attribute__((warn_unused_result)) uint32_t dock_tab_at(const DockLayout *layout, SdkPoint point);
__attribute__((warn_unused_result)) uint32_t dock_along(SdkSize size, bool row);
__attribute__((warn_unused_result)) SdkSize dock_sized(uint32_t main, uint32_t cross, bool row);
__attribute__((warn_unused_result)) uint32_t dock_first_tab(const DockLayout *layout, uint32_t node);
__attribute__((warn_unused_result)) uint32_t dock_before(const DockLayout *layout, uint32_t node);
__attribute__((warn_unused_result)) uint32_t dock_bar_place(const DockLayout *layout, uint32_t bar);
__attribute__((warn_unused_result)) uint32_t dock_bar_number(const DockLayout *layout, uint32_t bar);
__attribute__((warn_unused_result)) uint32_t dock_bar_of(const DockLayout *layout, uint32_t place);
__attribute__((warn_unused_result)) uint32_t dock_bar_beside(const DockLayout *layout, uint32_t place, bool back);
__attribute__((warn_unused_result)) bool dock_bar_row(const DockLayout *layout, uint32_t bar);
__attribute__((warn_unused_result)) uint32_t dock_bar_start(const DockLayout *layout, uint32_t bar);
__attribute__((warn_unused_result)) DockSpot dock_bar_spot(const DockLayout *layout, uint32_t bar, uint32_t reach);
__attribute__((warn_unused_result)) uint32_t dock_bar_at(const DockLayout *layout, SdkPoint point, uint32_t reach);
__attribute__((warn_unused_result)) uint32_t dock_place_at(const DockLayout *layout, SdkPoint point);
__attribute__((warn_unused_result)) uint32_t dock_bar_share(const DockLayout *layout, uint32_t bar);
__attribute__((warn_unused_result)) uint32_t dock_share_beside(const DockLayout *layout, uint32_t bar, bool back);
__attribute__((warn_unused_result)) uint32_t dock_share_at(const DockLayout *layout, uint32_t bar, uint32_t start);
void dock_hold_bar(DockLayout *layout);
__attribute__((warn_unused_result)) uint32_t dock_title_inset(uint32_t width, uint32_t text, uint32_t padding);

#endif
