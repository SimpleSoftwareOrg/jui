#ifndef JUI_PACKAGES_OVERLAY_SRC_PARTS_H
#define JUI_PACKAGES_OVERLAY_SRC_PARTS_H

#include <stdbool.h>

#include "catalog.h"
#include "packages/overlay/overlay.h"

enum {
    overlay_halves = 2,
    overlay_dialog_width = 480,
    overlay_sheet_width = 360,
    overlay_menu_width = 200,
    overlay_touch_target = 44,
    overlay_toast_width = 344,
    overlay_icon_count = 59,
    overlay_icon_check = 8,
    overlay_icon_close = 9,
    overlay_icon_error = 14,
    overlay_icon_info = 21,
    overlay_icon_warning = 58
};

uint32_t overlay_choice(SdkNode node, uint32_t slot, uint32_t count);
uint32_t overlay_less(uint32_t first, uint32_t second);
uint32_t overlay_more(uint32_t first, uint32_t second);
uint32_t overlay_centered(uint32_t outer, uint32_t inner);
uint32_t overlay_bounded(SdkSize max, uint32_t preferred);
uint32_t overlay_column(void);
void overlay_hide_from(SdkNode node, uint32_t first);
bool overlay_shown(SdkNode node, uint32_t slot);
uint32_t overlay_heading(SdkNode node, uint32_t slot, uint32_t width);
bool overlay_activates(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t overlay_states(SdkNode node);

bool overlay_closing(uint32_t kind, uint32_t argument);
bool overlay_live(SdkNode node, uint32_t slot, SdkSize max);
bool overlay_focus_within(SdkNode node);
void overlay_settle(SdkNode node, uint32_t state);

void overlay_dialog_constrain(SdkNode node, SdkSize max);
void overlay_sheet_constrain(SdkNode node, SdkSize max);
void overlay_popover_constrain(SdkNode node, SdkSize max);
void overlay_menu_constrain(SdkNode node, SdkSize max);
void overlay_context_constrain(SdkNode node, SdkSize max);
void overlay_toast_constrain(SdkNode node, SdkSize max);
SdkSize overlay_dialog_measure(SdkNode node, SdkSize max);
void overlay_dialog_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t overlay_dialog_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize overlay_sheet_measure(SdkNode node, SdkSize max);
void overlay_sheet_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t overlay_sheet_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize overlay_anchor_measure(SdkNode node, SdkSize max);
void overlay_popover_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t overlay_popover_event(SdkNode node, uint32_t kind, uint32_t argument);
void overlay_menu_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t overlay_menu_event(SdkNode node, uint32_t kind, uint32_t argument);
void overlay_context_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t overlay_context_event(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t overlay_tooltip_event(SdkNode node, uint32_t kind, uint32_t argument);
void overlay_tooltip_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize overlay_item_measure(SdkNode node, SdkSize max);
void overlay_item_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t overlay_item_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize overlay_toast_measure(SdkNode node, SdkSize max);
void overlay_toast_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t overlay_toast_event(SdkNode node, uint32_t kind, uint32_t argument);
void overlay_panel(SdkNode node, uint32_t first, SdkPoint point);
SdkSize overlay_panel_size(SdkNode node, uint32_t first);

#endif
