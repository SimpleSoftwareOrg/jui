#ifndef JUI_PACKAGES_NAV_SRC_PARTS_H
#define JUI_PACKAGES_NAV_SRC_PARTS_H

#include <stdbool.h>

#include "catalog.h"
#include "packages/nav/nav.h"

enum {
    nav_halves = 2,
    nav_icon_letters = 11,
    nav_icon_parts = 8,
    nav_icon_step = 4,
    nav_rail_width = 80,
    nav_rail_letters = 4,
    nav_bar_item_most = 168,
    nav_drawer_width = 256,
    nav_icon_chevron = 3,
    nav_icon_check = 8,
    nav_icon_close = 9,
    nav_icon_error = 14,
    nav_icon_warning = 58,
    nav_item_icon_only = 1,
    nav_item_current = 2,
    nav_item_row = 4,
    nav_item_dense = 8,
    nav_side_inset = 16,
    nav_side_foot = 32,
    nav_item_bar = 64,
    nav_side_dialog = 128,
    nav_note_safe_bytes = 248,
    nav_utf8_tail_mask = 0xC0,
    nav_utf8_tail = 0x80,
    nav_call_total = 2,
    nav_text_needs_you = 6,
    nav_text_trouble = 7,
    nav_text_total = 8
};

typedef struct {
    uint32_t room;
    uint32_t joint;
    uint32_t across;
    uint32_t line;
    uint32_t widest;
} TrailFlow;

extern const SdkFunction nav_calls[nav_call_total];
extern const char *const nav_texts[nav_text_total];

__attribute__((warn_unused_result)) static inline uint32_t nav_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

__attribute__((warn_unused_result)) static inline uint32_t nav_minus(uint32_t whole, uint32_t part) {
    return whole > part ? whole - part : 0;
}

__attribute__((warn_unused_result)) static inline uint32_t nav_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

__attribute__((warn_unused_result)) static inline uint32_t nav_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / nav_halves : 0;
}

__attribute__((warn_unused_result)) static inline uint32_t nav_stack_word(uint32_t axis, uint32_t justify, uint32_t align) {
    return axis << sdk_stack_axis_shift | justify << sdk_stack_justify_shift | align << sdk_stack_align_shift |
           sdk_token_gap << sdk_stack_gap_shift;
}
__attribute__((warn_unused_result)) uint32_t nav_flow_line(SdkNode node, uint32_t height);
__attribute__((warn_unused_result)) uint32_t nav_fitted(const TrailFlow *flow, uint32_t width);
__attribute__((warn_unused_result)) uint32_t nav_flow_next(TrailFlow *flow, uint32_t width);
__attribute__((warn_unused_result)) uint32_t nav_icon_side(void);
__attribute__((warn_unused_result)) uint32_t nav_marker_side(void);
__attribute__((warn_unused_result)) uint32_t nav_step_width(SdkSize title);
void nav_mark_items(SdkNode node, uint32_t slot, uint32_t row);
void nav_put_text(const char *word);
__attribute__((warn_unused_result)) uint32_t nav_put_slot(SdkNode node, uint32_t slot, uint32_t points);
__attribute__((warn_unused_result)) uint32_t nav_child_inset(SdkNode child);
__attribute__((warn_unused_result)) uint32_t nav_side_place(SdkNode node, SdkPoint point, SdkSize size, uint32_t flags);
void nav_host_history(SdkNode node);
void nav_go(SdkNode item);
void nav_host_constrain(SdkNode node, SdkSize max);
void nav_drawer_constrain(SdkNode node, SdkSize max);

__attribute__((warn_unused_result)) SdkSize nav_host_measure(SdkNode node, SdkSize max);
void nav_host_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t nav_host_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize nav_item_measure(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) uint32_t nav_item_words(uint32_t state);
__attribute__((warn_unused_result)) uint32_t nav_item_words_top(SdkPoint point, SdkSize size);
void nav_item_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t nav_item_event(SdkNode node, uint32_t kind, uint32_t argument);
void nav_edge_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize nav_bar_measure(SdkNode node, SdkSize max);
void nav_bar_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize nav_rail_measure(SdkNode node, SdkSize max);
void nav_rail_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize nav_drawer_measure(SdkNode node, SdkSize max);
void nav_drawer_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t nav_drawer_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize nav_crumbs_measure(SdkNode node, SdkSize max);
void nav_crumbs_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize nav_steps_measure(SdkNode node, SdkSize max);
void nav_steps_paint(SdkNode node, SdkPoint point, SdkSize size);
void nav_panes_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize nav_panes_measure(SdkNode node, SdkSize max);
void nav_panes_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t nav_panes_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif
