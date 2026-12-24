#ifndef JUI_CORE_COMPONENTS_BASIC_SRC_PARTS_H
#define JUI_CORE_COMPONENTS_BASIC_SRC_PARTS_H

#include <stdbool.h>

#include "core/components/basic/basic.h"

enum {
    basic_halves = 2,
    basic_field_width = 240,
    basic_field_limit_cap = 65536,
    basic_date_fine = 0,
    basic_date_unshaped = 1,
    basic_date_outside = 2,
    basic_date_unreal = 3,
    basic_icon_unknown = 19,
    basic_icon_refresh = 38,
    basic_icon_down = 59
};

uint32_t basic_centered(uint32_t outer, uint32_t inner);
uint32_t basic_states(SdkNode node);
void basic_disable(SdkNode node, uint32_t slot);
uint32_t basic_error(SdkNode node, uint32_t slot);

SdkSize basic_text_measure(SdkNode node, SdkSize max);
void basic_text_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_row_measure(SdkNode node, SdkSize max);
void basic_row_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_column_measure(SdkNode node, SdkSize max);
void basic_column_paint(SdkNode node, SdkPoint point, SdkSize size);
void basic_list_constrain(SdkNode node, SdkSize max);
SdkSize basic_list_measure(SdkNode node, SdkSize max);
void basic_list_paint(SdkNode node, SdkPoint point, SdkSize size);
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
SdkPoint basic_editor_marked(SdkNode node, uint32_t slot, uint32_t style, SdkPoint origin);
void basic_editor_caret(SdkPoint caret);
uint32_t basic_editor_press(SdkNode node, uint32_t slot, uint32_t style, SdkPoint where);
uint32_t basic_field_event(SdkNode node, uint32_t kind, uint32_t argument);
const char *basic_date_format(SdkNode node);
uint32_t basic_date_keyboard(SdkNode node);
uint32_t basic_date_fault(SdkNode node);
void basic_date_from_dotted(SdkNode node);
bool basic_date_judged(SdkNode node);
void basic_put_text(const char *text);
bool basic_date_note(SdkNode node, uint32_t fault);
SdkSize basic_icon_measure(SdkNode node, SdkSize max);
void basic_icon_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_image_measure(SdkNode node, SdkSize max);
SdkSize basic_video_measure(SdkNode node, SdkSize max);
void basic_video_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_audio_measure(SdkNode node, SdkSize max);
void basic_audio_paint(SdkNode node, SdkPoint point, SdkSize size);
void basic_image_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize basic_slider_measure(SdkNode node, SdkSize max);
void basic_slider_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_slider_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize basic_choice_measure(SdkNode node, SdkSize max);
void basic_choice_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_choice_event(SdkNode node, uint32_t kind, uint32_t argument);
void basic_tabs_constrain(SdkNode node, SdkSize max);
SdkSize basic_tabs_measure(SdkNode node, SdkSize max);
void basic_tabs_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_tabs_event(SdkNode node, uint32_t kind, uint32_t argument);
void basic_modal_constrain(SdkNode node, SdkSize max);
SdkSize basic_modal_measure(SdkNode node, SdkSize max);
void basic_modal_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t basic_modal_event(SdkNode node, uint32_t kind, uint32_t argument);
bool basic_is_dialog(SdkNode node);
bool basic_in_dialog(SdkNode node);
uint32_t basic_tab_title(uint32_t slot, uint32_t index);

#endif
