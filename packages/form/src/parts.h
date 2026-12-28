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
void form_put_bytes(const uint8_t *text, uint32_t length);
void form_put_month(uint32_t month);
void form_put_weekday(uint32_t day, uint32_t letters);
void form_scratch_text(SdkNode node, uint32_t slot);
void form_draw_bytes(SdkNode node, const uint8_t *text, uint32_t length, SdkPoint point);
uint32_t form_editor_hit(SdkNode node, uint32_t slot, SdkPoint where);
void form_editor_caret(SdkNode node, uint32_t slot, SdkPoint text, uint32_t value);
void form_choose(SdkNode option);
bool form_chosen(SdkNode option);
uint32_t form_select_letter(SdkNode select, uint32_t start, uint32_t letter);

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

enum {
    form_entry_main_bit = 0x100000,
    form_entry_wide_bit = 0x200000,
    form_entry_chosen_bit = 0x400000,
    form_entry_time_shift = 23,
    form_entry_time_max = 511,
    form_icon_check = 8,
    form_icon_error = 14,
    form_icon_warning = 58,
    form_icon_count = 59
};

typedef struct {
    uint32_t today;
    uint32_t chosen;
    uint16_t column;
    uint16_t time_column;
    uint16_t title_height;
    uint16_t day_height;
    uint8_t body;
    uint8_t sign;
    uint8_t dot;
    uint8_t bar_width;
    uint8_t bar_height;
    uint8_t sign_gap;
    uint8_t gap;
    uint8_t line_body;
    uint8_t line_caption;
    uint8_t weeks;
    uint8_t start;
    uint8_t wide;
    uint8_t counts;
    uint8_t entries_mode;
} FormEntriesMetrics;

typedef struct {
    SdkPoint point;
    uint32_t serial;
    uint32_t box;
    uint32_t width;
} FormDayCell;

void form_day_mark(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks, uint32_t height);
void form_entry_sync(SdkNode node, uint32_t shown, uint32_t days, bool wide);
void form_entry_metrics(FormEntriesMetrics *metrics);
uint32_t form_entry_tone(SdkNode entry);
uint32_t form_entry_icon(SdkNode entry);
uint32_t form_entry_tone_colour(uint32_t tone);
void form_entry_bar(SdkPoint point, uint32_t height, SdkSize bar, uint32_t colour);
void form_entry_sign(SdkNode entry, SdkPoint point, uint32_t height, const FormEntriesMetrics *metrics);
uint32_t form_entry_day_count(SdkNode node, uint32_t serial);
uint32_t form_entry_day_worst(SdkNode node, uint32_t serial, uint32_t *main_tone, bool *has_main);
uint32_t form_entry_sign_width(SdkNode child, const FormEntriesMetrics *metrics);
uint32_t form_entry_next(SdkNode node, uint32_t serial, uint32_t previous, bool by_time);
uint32_t form_entry_row_height(SdkNode entry, uint32_t width, const FormEntriesMetrics *metrics);
void form_entry_hide_unplaced(SdkNode node, uint32_t from, uint32_t end, bool wide);
void form_entry_emit_a11y(SdkNode node, uint32_t from, uint32_t end, bool wide);
uint32_t form_entry_append_alerts(SdkNode node, uint32_t serial, uint32_t want_tone);
void form_entry_put_trouble(SdkNode entry);
void form_entry_put_decimal(uint32_t value);
void form_entry_put_comma(void);
void form_entry_put_alert(bool is_error);
void form_entry_put_today(void);
void form_entry_put_nothing(void);
void form_entry_put_more(uint32_t count);
void form_entry_put_month(uint32_t month);
void form_entry_heading(uint32_t serial);
SdkSize form_entry_measure(SdkNode node, SdkSize max);
void form_entry_paint(SdkNode node, SdkPoint point, SdkSize size);
uint32_t form_entry_event(SdkNode node, uint32_t kind, uint32_t argument);
uint32_t form_entries_line(const FormEntriesMetrics *metrics);
bool form_entries_cramped(uint32_t column);
uint32_t form_entries_number(uint32_t column);
uint32_t form_entries_inner(uint32_t width, uint32_t gap);
void form_entries_cell(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics);
bool form_entries_active(SdkNode node);
uint32_t form_entries_column(SdkNode node, uint32_t width);
uint32_t form_entries_inset(SdkNode node);
SdkSize form_entries_measure(SdkNode node, SdkSize max);
void form_entries_paint(SdkNode node, SdkPoint point, SdkSize size, const FormDayMarks *marks);
uint32_t form_entries_hit(SdkNode node, const FormDayMarks *marks, SdkPoint where);

#endif
