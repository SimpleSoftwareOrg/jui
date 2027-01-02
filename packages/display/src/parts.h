#ifndef JUI_PACKAGES_DISPLAY_SRC_PARTS_H
#define JUI_PACKAGES_DISPLAY_SRC_PARTS_H

#include "catalog.h"
#include "packages/display/display.h"

enum {
    display_halves = 2,
    display_indent = 24,
    display_dot = 10,
    display_icon_chevron = 3,
    display_icon_check = 8,
    display_icon_error = 14,
    display_icon_warning = 58,
    display_qr_text_cap = 180,
    display_ratio_scale = 1000,
    display_ratio_unset = 800,
    display_ratio_least = 100,
    display_ratio_most = 10000,
    display_picture_width = 240
};

__attribute__((warn_unused_result)) uint32_t display_less(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t display_more(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t display_centered(uint32_t outer, uint32_t inner);
__attribute__((warn_unused_result)) uint32_t display_fill(SdkSize max, uint32_t fallback);
void display_item_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) uint32_t display_choice(SdkNode node, uint32_t slot, uint32_t count);

__attribute__((warn_unused_result)) uint32_t display_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity);
void display_select(SdkNode item);
__attribute__((warn_unused_result)) bool display_tree_open(SdkNode node);
__attribute__((warn_unused_result)) uint32_t display_item_key(SdkNode node, uint32_t key);
__attribute__((warn_unused_result)) uint32_t display_item_letter(SdkNode node, uint32_t letter);

__attribute__((warn_unused_result)) SdkSize display_tree_measure(SdkNode node, SdkSize max);
void display_tree_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize display_item_measure(SdkNode node, SdkSize max);
void display_item_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t display_item_event(SdkNode node, uint32_t kind, uint32_t argument);
void display_timeline_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize display_timeline_measure(SdkNode node, SdkSize max);
void display_timeline_paint(SdkNode node, SdkPoint point, SdkSize size);
void display_event_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize display_event_measure(SdkNode node, SdkSize max);
void display_event_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize display_picture_measure(SdkNode node, SdkSize max);
void display_picture_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize display_qr_measure(SdkNode node, SdkSize max);
void display_qr_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif
