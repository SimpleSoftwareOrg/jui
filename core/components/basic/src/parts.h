#ifndef JUI_CORE_COMPONENTS_BASIC_SRC_PARTS_H
#define JUI_CORE_COMPONENTS_BASIC_SRC_PARTS_H

#include <stdbool.h>

#include "core/components/basic/basic.h"

enum {
    basic_halves = 2,
    basic_field_width = 240
};

uint32_t basic_centered(uint32_t outer, uint32_t inner);

SdkSize basic_text_measure(SdkNode node, SdkSize max);
void basic_text_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_row_measure(SdkNode node, SdkSize max);
void basic_row_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_column_measure(SdkNode node, SdkSize max);
void basic_column_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_list_measure(SdkNode node, SdkSize max);
void basic_list_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_list_event(SdkNode node, uint32_t kind, uint32_t argument);
void basic_card_constrain(SdkNode node, SdkSize max);
SdkSize basic_card_measure(SdkNode node, SdkSize max);
void basic_card_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_divider_measure(SdkNode node, SdkSize max);
void basic_divider_paint(SdkNode node, SdkPoint point, SdkSize size);
void basic_button_constrain(SdkNode node, SdkSize max);
SdkSize basic_button_measure(SdkNode node, SdkSize max);
void basic_button_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_button_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize basic_check_measure(SdkNode node, SdkSize max);
void basic_check_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_check_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize basic_field_measure(SdkNode node, SdkSize max);
void basic_field_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_field_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize basic_icon_measure(SdkNode node, SdkSize max);
void basic_icon_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_image_measure(SdkNode node, SdkSize max);
void basic_image_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_slider_measure(SdkNode node, SdkSize max);
void basic_slider_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_slider_event(SdkNode node, uint32_t kind, uint32_t argument);

#endif
