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
    basic_date_text_cap = 40,
    basic_date_day_length = 10,
    basic_date_day = 1,
    basic_date_clock = 2,
    basic_date_moment = 3,
    basic_date_shapes = 4,
    basic_icon_unknown = 19,
    basic_icon_refresh = 38,
    basic_icon_down = 59,
    basic_word_bytes = 16
};

__attribute__((warn_unused_result)) uint32_t basic_centered(uint32_t outer, uint32_t inner);
__attribute__((warn_unused_result)) uint32_t basic_states(SdkNode node);
void basic_mark_disabled(SdkNode node, uint32_t slot);
void basic_disable(SdkNode node);
__attribute__((warn_unused_result)) uint32_t basic_note_height(SdkNode node, uint32_t slot, uint32_t width);
void basic_note_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t width);
__attribute__((warn_unused_result)) uint32_t basic_failed(SdkNode node, uint32_t checks, uint32_t value);
__attribute__((warn_unused_result)) uint32_t basic_number_loss(SdkNode node);
__attribute__((warn_unused_result)) uint32_t basic_error(SdkNode node, uint32_t checks, uint32_t value);
__attribute__((warn_unused_result)) uint32_t basic_listed(SdkNode node, uint32_t slot, uint32_t values, uint32_t count);

typedef struct {
    int32_t low;
    int32_t high;
    int32_t step;
} BasicRange;

typedef struct {
    uint32_t row;
    uint32_t gap;
    uint32_t width;
    uint32_t left;
    uint32_t top;
    bool chips;
    bool placed;
    uint32_t query;
} BasicPlace;

__attribute__((warn_unused_result)) SdkSize basic_text_measure(SdkNode node, SdkSize max);
void basic_text_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize basic_row_measure(SdkNode node, SdkSize max);
void basic_row_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize basic_column_measure(SdkNode node, SdkSize max);
void basic_column_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) bool basic_has_rows(SdkNode node);
__attribute__((warn_unused_result)) bool basic_flush(SdkNode node);
__attribute__((warn_unused_result)) bool basic_in_row(SdkNode node);
__attribute__((warn_unused_result)) SdkSize basic_rows_walk(SdkNode node, SdkPoint point, SdkSize size, bool place);
void basic_list_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize basic_list_measure(SdkNode node, SdkSize max);
void basic_list_paint(SdkNode node, SdkPoint point, SdkSize size);
void basic_card_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize basic_card_measure(SdkNode node, SdkSize max);
void basic_card_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize basic_divider_measure(SdkNode node, SdkSize max);
void basic_divider_paint(SdkNode node, SdkPoint point, SdkSize size);
void basic_button_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize basic_button_measure(SdkNode node, SdkSize max);
void basic_button_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t basic_button_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize basic_check_measure(SdkNode node, SdkSize max);
void basic_check_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t basic_check_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize basic_field_measure(SdkNode node, SdkSize max);
void basic_field_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkPoint basic_editor_marked(SdkNode node, uint32_t slot, uint32_t style, SdkPoint origin);
void basic_editor_caret(SdkPoint caret);
__attribute__((warn_unused_result)) uint32_t basic_editor_press(SdkNode node, uint32_t slot, uint32_t style, SdkPoint where);
__attribute__((warn_unused_result)) uint32_t basic_field_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) uint32_t basic_date_shape(SdkNode node);
__attribute__((warn_unused_result)) uint32_t basic_date_keyboard(SdkNode node);
__attribute__((warn_unused_result)) uint32_t basic_date_fault(SdkNode node);
void basic_date_from_typed(SdkNode node);
__attribute__((warn_unused_result)) bool basic_date_worded(SdkNode node);
__attribute__((warn_unused_result)) bool basic_date_judged(SdkNode node);
void basic_put_text(const char *text);
__attribute__((warn_unused_result)) bool basic_date_note(SdkNode node, uint32_t fault);
extern const char basic_date_formats[];
extern const uint8_t basic_date_format_at[basic_date_shapes];
extern const uint8_t basic_date_lengths[basic_date_shapes];
__attribute__((warn_unused_result)) uint32_t basic_date_read(SdkNode node, uint32_t slot, uint8_t *bytes);
__attribute__((warn_unused_result)) uint32_t basic_date_held(const uint8_t *bytes, uint32_t length, const char *format, uint32_t need);
__attribute__((warn_unused_result)) uint32_t basic_date_number_at(const uint8_t *bytes, uint32_t first, uint32_t digits);
__attribute__((warn_unused_result)) bool basic_date_real_day(const uint8_t *bytes);
__attribute__((warn_unused_result)) bool basic_date_well_formed(const uint8_t *bytes, uint32_t length, uint32_t shape);
__attribute__((warn_unused_result)) uint32_t basic_date_bound(SdkNode node, uint32_t slot, uint32_t shape, uint8_t *bound);
__attribute__((warn_unused_result)) SdkSize basic_icon_measure(SdkNode node, SdkSize max);
void basic_icon_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize basic_image_measure(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize basic_video_measure(SdkNode node, SdkSize max);
void basic_video_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize basic_audio_measure(SdkNode node, SdkSize max);
void basic_audio_paint(SdkNode node, SdkPoint point, SdkSize size);
void basic_image_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize basic_slider_measure(SdkNode node, SdkSize max);
void basic_slider_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t basic_ratio(uint32_t part, uint32_t whole, uint32_t length);
void basic_slider_range(SdkNode node, BasicRange *range);
__attribute__((warn_unused_result)) int32_t basic_slider_snapped(SdkNode node, const BasicRange *range, int32_t value);
__attribute__((warn_unused_result)) uint32_t basic_slider_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize basic_choice_measure(SdkNode node, SdkSize max);
void basic_choice_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkPoint basic_place_next(BasicPlace *place, uint32_t span);
__attribute__((warn_unused_result)) uint32_t basic_choice_event(SdkNode node, uint32_t kind, uint32_t argument);
void basic_tabs_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize basic_tabs_measure(SdkNode node, SdkSize max);
void basic_tabs_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t basic_tabs_event(SdkNode node, uint32_t kind, uint32_t argument);
void basic_modal_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize basic_modal_measure(SdkNode node, SdkSize max);
void basic_modal_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t basic_modal_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) bool basic_is_dialog(SdkNode node);
__attribute__((warn_unused_result)) bool basic_in_dialog(SdkNode node);
__attribute__((warn_unused_result)) uint32_t basic_tab_title(uint32_t slot, uint32_t index);

#endif
