#ifndef JUI_PACKAGES_FORM_SRC_PARTS_H
#define JUI_PACKAGES_FORM_SRC_PARTS_H

#include "catalog.h"
#include "packages/form/form.h"

enum {
    form_halves = 2,
    form_decimal = 10,
    form_more_width = 40,
    form_tag_quarter = 4,
    form_field_width = 240,
    form_week_days = 7,
    form_month_rows = 6,
    form_icon_calendar = 5,
    form_icon_down = 59,
    form_year_months = 12,
    form_serial_mask = 0xFFFFF,
    form_hit_none = 0,
    form_hit_previous = 1,
    form_hit_next = 2
};

typedef struct {
    SdkPoint point;
    SdkSize size;
} FormBox;

typedef struct {
    uint32_t shown;
    uint32_t first;
    uint32_t last;
    uint32_t cursor;
    uint32_t least;
    uint32_t most;
    uint32_t marked;
    bool ring;
    bool preview;
    bool week;
    uint32_t start;
    uint32_t column;
    uint32_t end;
    uint32_t pointed;
    uint32_t chosen_first;
    uint32_t chosen_last;
} FormDayMarks;

uint32_t form_less(uint32_t first, uint32_t second);
uint32_t form_more(uint32_t first, uint32_t second);
uint32_t form_centered(uint32_t outer, uint32_t inner);
uint32_t form_fill(SdkSize max, uint32_t fallback);
void form_hide_from(SdkNode node, uint32_t first);
bool form_activates(uint32_t kind, uint32_t argument);
uint32_t form_held(uint32_t kind);
SdkSize form_field_measure(SdkNode node, uint32_t label, SdkSize max);
uint32_t form_states(SdkNode node);
SdkPoint form_field_box(SdkNode node, uint32_t label, SdkPoint point, SdkSize size);
SdkPoint form_field_draw(SdkNode node, uint32_t label, SdkPoint point, SdkSize size);
SdkPoint form_field_marked(SdkNode node, uint32_t label, FormBox box, uint32_t extra);
SdkPoint form_field_box_marked(SdkNode node, uint32_t label, FormBox box, uint32_t extra);
uint32_t form_field_line(SdkNode node, uint32_t label);
uint32_t form_text_lines(SdkNode node, uint32_t slot, uint32_t style, uint32_t width);

uint32_t form_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity);
void form_write_text(SdkNode node, uint32_t slot, const uint8_t *text, uint32_t length);
void form_scratch_of(const uint8_t *text, uint32_t length);
void form_scratch_date(uint32_t serial);
void form_scratch_text(SdkNode node, uint32_t slot);
void form_draw_bytes(SdkNode node, const uint8_t *text, uint32_t length, SdkPoint point);
uint32_t form_editor_hit(SdkNode node, uint32_t slot, SdkPoint where);
void form_editor_caret(SdkNode node, uint32_t slot, SdkPoint text, uint32_t value);
void form_choose(SdkNode option);
bool form_chosen(SdkNode option);

void form_select_constrain(SdkNode node, SdkSize max);
SdkSize form_select_measure(SdkNode node, SdkSize max);
void form_select_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_select_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize form_option_measure(SdkNode node, SdkSize max);
void form_option_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_option_event(SdkNode node, uint32_t kind, uint32_t argument);
void form_suggest_constrain(SdkNode node, SdkSize max);
void form_suggest_take(SdkNode option);
SdkSize form_suggest_measure(SdkNode node, SdkSize max);
void form_suggest_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_suggest_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize form_range_measure(SdkNode node, SdkSize max);
void form_range_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_range_event(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t form_calendar_column(uint32_t width);
SdkSize form_month_size(uint32_t width);
SdkSize form_week_size(uint32_t width);
uint32_t form_month_start(uint32_t serial);
uint32_t form_serial_in(SdkNode node, uint32_t slot);
void form_write_serial(SdkNode node, uint32_t slot, uint32_t serial, uint32_t length);
bool form_allowed(const FormDayMarks *marks, uint32_t serial);
uint32_t form_month_inset(SdkNode node);
void form_month_paint(SdkNode node, SdkPoint point, const FormDayMarks *marks);
void form_month_a11y(SdkNode node, const FormDayMarks *marks, uint32_t label, uint32_t flags);
uint32_t form_cursor_moved(uint32_t serial, uint32_t key, uint32_t start);
uint32_t form_week_start(SdkNode node, uint32_t slot);
uint32_t form_month_word(const FormDayMarks *marks);
uint32_t form_month_hit(const FormDayMarks *marks, SdkPoint where);
void form_month_point(SdkNode node, FormDayMarks *marks, uint32_t hit);
SdkSize form_calendar_measure(SdkNode node, SdkSize max);
void form_calendar_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_calendar_event(SdkNode node, uint32_t kind, uint32_t argument);
void form_money_constrain(SdkNode node, SdkSize max);
SdkSize form_money_measure(SdkNode node, SdkSize max);
void form_money_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_money_event(SdkNode node, uint32_t kind, uint32_t argument);
void form_layout_constrain(SdkNode node, SdkSize max);
SdkSize form_layout_measure(SdkNode node, SdkSize max);
void form_layout_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize form_item_measure(SdkNode node, SdkSize max);
void form_item_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif
