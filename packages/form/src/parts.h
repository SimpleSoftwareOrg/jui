#ifndef JUI_PACKAGES_FORM_SRC_PARTS_H
#define JUI_PACKAGES_FORM_SRC_PARTS_H

#include "catalog.h"
#include "packages/form/form.h"

enum {
    form_halves = 2,
    form_field_width = 240,
    form_week_days = 7,
    form_month_rows = 6,
    form_icon_calendar = 5,
    form_icon_down = 27
};

typedef struct {
    uint32_t first;
    uint32_t last;
    uint32_t cursor;
    bool ring;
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
uint32_t form_field_line(SdkNode node, uint32_t label);

uint32_t form_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity);
void form_write_text(SdkNode node, uint32_t slot, const uint8_t *text, uint32_t length);
void form_draw_bytes(SdkNode node, const uint8_t *text, uint32_t length, SdkPoint point);
void form_choose(SdkNode option);
bool form_chosen(SdkNode option);
FormDate form_today(void);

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
uint32_t form_calendar_cell(void);
SdkSize form_month_size(void);
FormDate form_month_of(SdkNode node, uint32_t slot);
uint32_t form_day_in(SdkNode node, uint32_t slot, FormDate month);
void form_month_paint(SdkNode node, FormDate month, SdkPoint point, FormDayMarks marks);
uint32_t form_day_moved(uint32_t day, uint32_t key, uint32_t days);
uint32_t form_day_at(FormDate month, SdkPoint where);
SdkSize form_calendar_measure(SdkNode node, SdkSize max);
void form_calendar_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_calendar_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize form_money_measure(SdkNode node, SdkSize max);
void form_money_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_money_event(SdkNode node, uint32_t kind, uint32_t argument);
SdkSize form_layout_measure(SdkNode node, SdkSize max);
void form_layout_paint(SdkNode node, SdkPoint point, SdkSize size);
SdkSize form_item_measure(SdkNode node, SdkSize max);
void form_item_paint(SdkNode node, SdkPoint point, SdkSize size);

#endif
