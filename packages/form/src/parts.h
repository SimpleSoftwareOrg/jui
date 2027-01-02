#ifndef JUI_PACKAGES_FORM_SRC_PARTS_H
#define JUI_PACKAGES_FORM_SRC_PARTS_H

#include "catalog.h"
#include "packages/form/form.h"

enum {
    form_halves = 2,
    form_decimal = 10,
    form_tag_quarter = 4,
    form_field_width = 240,
    form_week_days = 7,
    form_month_rows = 6,
    form_icon_calendar = 5,
    form_icon_down = 59,
    form_year_months = 12,
    form_serial_mask = 0xFFFFF,
    form_height_shift = 20,
    form_mark_picking = 0x100000,
    form_mark_weekly = 0x200000,
    form_slot_shift = 8,
    form_hit_none = 0,
    form_hit_previous = 1,
    form_hit_next = 2,
    form_pan_shift = 26,
    form_pan_back = 1,
    form_pan_next = 2,
    form_pan_turned = 3,
    form_pan_mouse = 4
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

__attribute__((warn_unused_result)) uint32_t form_less(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t form_more(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t form_centered(uint32_t outer, uint32_t inner);
__attribute__((warn_unused_result)) uint32_t form_fill(SdkSize max, uint32_t fallback);
void form_hide_from(SdkNode node, uint32_t first);
void form_panel_place(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) bool form_activates(uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) uint32_t form_held(uint32_t kind);
__attribute__((warn_unused_result)) SdkSize form_field_measure(SdkNode node, uint32_t label, SdkSize max);
__attribute__((warn_unused_result)) uint32_t form_states(SdkNode node);
__attribute__((warn_unused_result)) SdkPoint form_field_box(SdkNode node, uint32_t label, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkPoint form_field_draw(SdkNode node, uint32_t label, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkPoint form_field_marked(SdkNode node, uint32_t label, FormBox box, uint32_t extra);
__attribute__((warn_unused_result)) SdkPoint form_field_box_marked(SdkNode node, uint32_t label, FormBox box, uint32_t extra);
__attribute__((warn_unused_result)) uint32_t form_field_line(SdkNode node, uint32_t label);
__attribute__((warn_unused_result)) uint32_t form_field_height(SdkNode node, uint32_t label);
__attribute__((warn_unused_result)) uint32_t form_text_lines(SdkNode node, uint32_t slot, uint32_t style, uint32_t width);

__attribute__((warn_unused_result)) uint32_t form_read_text(SdkNode node, uint32_t slot, uint8_t *out, uint32_t capacity);
void form_write_text(SdkNode node, uint32_t slot, const uint8_t *text, uint32_t length);
void form_scratch_of(const uint8_t *text, uint32_t length);
void form_scratch_date(uint32_t serial);
void form_put_bytes(const uint8_t *text, uint32_t length);
void form_put_month(uint32_t month);
void form_put_weekday(uint32_t day, uint32_t letters);
void form_put_times(void);
void form_centered_scratch(SdkNode node, SdkPoint cell, SdkSize box, uint32_t style);
__attribute__((warn_unused_result)) uint32_t form_divider_thick(void);
void form_scratch_text(SdkNode node, uint32_t slot);
void form_draw_bytes(SdkNode node, const uint8_t *text, uint32_t length, SdkPoint point);
__attribute__((warn_unused_result)) uint32_t form_editor_hit(SdkNode node, uint32_t slot, SdkPoint where);
void form_editor_caret(SdkNode node, uint32_t slot, SdkPoint text, uint32_t value);
void form_choose(SdkNode option);
__attribute__((warn_unused_result)) bool form_chosen(SdkNode option);
__attribute__((warn_unused_result)) uint32_t form_select_letter(SdkNode select, uint32_t start, uint32_t letter);

void form_select_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize form_select_measure(SdkNode node, SdkSize max);
void form_select_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_select_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) bool form_list_key(uint32_t key);
__attribute__((warn_unused_result)) uint32_t form_list_target(uint32_t index, uint32_t last, uint32_t key);
__attribute__((warn_unused_result)) SdkSize form_option_measure(SdkNode node, SdkSize max);
void form_option_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_option_event(SdkNode node, uint32_t kind, uint32_t argument);
void form_suggest_constrain(SdkNode node, SdkSize max);
void form_suggest_take(SdkNode option, bool by_space);
__attribute__((warn_unused_result)) uint32_t form_suggest_type(SdkNode field, uint32_t edit, uint32_t argument);
__attribute__((warn_unused_result)) SdkSize form_suggest_measure(SdkNode node, SdkSize max);
void form_suggest_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_suggest_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) bool form_is_pane(SdkNode node);
__attribute__((warn_unused_result)) SdkSize form_range_measure(SdkNode node, SdkSize max);
void form_range_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_range_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) uint32_t form_month_row_height(void);
__attribute__((warn_unused_result)) bool form_month_cramped(uint32_t column);
void form_month_title(uint32_t shown);
void form_calendar_icon(SdkPoint point, uint32_t width, uint32_t inside_top, uint32_t style);
__attribute__((warn_unused_result)) uint32_t form_calendar_column(uint32_t width);
__attribute__((warn_unused_result)) SdkSize form_month_size(uint32_t width);
__attribute__((warn_unused_result)) SdkSize form_week_size(uint32_t width);
__attribute__((warn_unused_result)) uint32_t form_month_start(uint32_t serial);
__attribute__((warn_unused_result)) uint32_t form_serial_in(SdkNode node, uint32_t slot);
void form_write_serial(SdkNode node, uint32_t slot, uint32_t serial, uint32_t length);
__attribute__((warn_unused_result)) bool form_allowed(const FormDayMarks *marks, uint32_t serial);
void form_marks_range(FormDayMarks *marks, uint32_t first, uint32_t end, uint32_t cursor_flags);
__attribute__((warn_unused_result)) bool form_range_picking(SdkNode node, uint32_t slot);
__attribute__((warn_unused_result)) bool form_range_pick(SdkNode node, uint32_t serial, uint32_t slots);
__attribute__((warn_unused_result)) uint32_t form_month_inset(SdkNode node);
void form_paint_turn(SdkPoint cell, SdkSize box, uint32_t turn, uint32_t pointed);
void form_paint_outline(SdkPoint cell, SdkSize size, uint32_t box);
void form_month_paint(SdkNode node, SdkPoint point, const FormDayMarks *marks);
void form_month_a11y(SdkNode node, const FormDayMarks *marks, uint32_t label, uint32_t flags);
void form_month_arrows(SdkNode node, SdkPoint point, SdkSize box);
__attribute__((warn_unused_result)) uint32_t form_cursor_moved(uint32_t serial, uint32_t key, uint32_t start);
__attribute__((warn_unused_result)) uint32_t form_month_turn(SdkNode node, uint32_t next, uint32_t keep);
__attribute__((warn_unused_result)) uint32_t form_month_pan(SdkNode node, uint32_t argument, int32_t *delta);
__attribute__((warn_unused_result)) uint32_t form_month_mouse(SdkNode node);
void form_month_drop_pan(SdkNode node);
__attribute__((warn_unused_result)) uint32_t form_month_context(SdkNode node);
__attribute__((warn_unused_result)) uint32_t form_week_start(SdkNode node, uint32_t slot);
__attribute__((warn_unused_result)) uint32_t form_month_word(const FormDayMarks *marks);
__attribute__((warn_unused_result)) uint32_t form_month_hit(const FormDayMarks *marks, SdkPoint where);
void form_month_point(SdkNode node, FormDayMarks *marks, uint32_t hit);
__attribute__((warn_unused_result)) uint32_t form_calendar_resting(SdkNode node);
__attribute__((warn_unused_result)) SdkSize form_calendar_measure(SdkNode node, SdkSize max);
void form_calendar_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_calendar_event(SdkNode node, uint32_t kind, uint32_t argument);
void form_money_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize form_money_measure(SdkNode node, SdkSize max);
void form_money_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_money_event(SdkNode node, uint32_t kind, uint32_t argument);
void form_layout_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize form_layout_measure(SdkNode node, SdkSize max);
void form_layout_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) SdkSize form_item_measure(SdkNode node, SdkSize max);
void form_item_paint(SdkNode node, SdkPoint point, SdkSize size);

enum {
    form_box_gap = 4,
    form_box_closed = sdk_box_button_borderless | sdk_variant_disabled << sdk_variant_shift,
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
    uint8_t boxes;
} FormEntriesMetrics;

typedef struct {
    SdkPoint point;
    uint32_t serial;
    uint32_t box;
    uint32_t width;
} FormDayCell;

__attribute__((warn_unused_result)) uint32_t form_day_a11y(SdkNode node, SdkPoint point, uint32_t serial_height, const FormDayMarks *marks);
__attribute__((warn_unused_result)) uint32_t form_day_box(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks,
                                                          const FormEntriesMetrics *metrics);
void form_day_mark(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks, uint32_t height);
void form_entry_sync(SdkNode node, uint32_t shown, uint32_t days, bool wide);
void form_entry_metrics(FormEntriesMetrics *metrics);
__attribute__((warn_unused_result)) uint32_t form_entry_tone(SdkNode entry);
__attribute__((warn_unused_result)) uint32_t form_entry_icon(SdkNode entry);
__attribute__((warn_unused_result)) uint32_t form_entry_tone_colour(uint32_t tone);
void form_entry_bar(SdkPoint point, uint32_t height, SdkSize bar, uint32_t colour);
void form_entry_sign(SdkNode entry, SdkPoint point, uint32_t height, const FormEntriesMetrics *metrics);
__attribute__((warn_unused_result)) uint32_t form_entry_day_count(SdkNode node, uint32_t serial);
__attribute__((warn_unused_result)) uint32_t form_entry_day_worst(SdkNode node, uint32_t serial, uint32_t *main_tone, bool *has_main);
__attribute__((warn_unused_result)) uint32_t form_entry_sign_width(SdkNode child, const FormEntriesMetrics *metrics);
__attribute__((warn_unused_result)) uint32_t form_entry_next(SdkNode node, uint32_t serial, uint32_t previous, bool by_time);
__attribute__((warn_unused_result)) uint32_t form_entry_row_height(SdkNode entry, uint32_t width, const FormEntriesMetrics *metrics);
void form_entry_hide_unplaced(SdkNode node, uint32_t from, uint32_t end, bool wide);
void form_entry_emit_a11y(SdkNode node, uint32_t from, uint32_t end, bool wide);
__attribute__((warn_unused_result)) uint32_t form_entry_append_alerts(SdkNode node, uint32_t serial, uint32_t want_tone);
void form_entry_put_trouble(SdkNode entry);
void form_entry_put_decimal(uint32_t value);
void form_entry_put_comma(void);
void form_entry_put_alert(bool is_error);
void form_entry_put_today(void);
void form_entry_put_nothing(void);
void form_entry_put_more(uint32_t count);
void form_entry_put_month(uint32_t month);
void form_entry_put_month_turn(bool previous, bool weekly);
void form_entry_heading(uint32_t serial);
__attribute__((warn_unused_result)) SdkSize form_entry_measure(SdkNode node, SdkSize max);
void form_entry_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_entry_event(SdkNode node, uint32_t kind, uint32_t argument);
__attribute__((warn_unused_result)) uint32_t form_entries_line(const FormEntriesMetrics *metrics);
__attribute__((warn_unused_result)) bool form_entries_cramped(uint32_t column);
__attribute__((warn_unused_result)) uint32_t form_entries_number(uint32_t column);
__attribute__((warn_unused_result)) uint32_t form_entries_inner(uint32_t width, uint32_t gap);
void form_entries_cell(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics);
__attribute__((warn_unused_result)) bool form_entries_active(SdkNode node);
__attribute__((warn_unused_result)) uint32_t form_entries_column(SdkNode node, uint32_t width);
__attribute__((warn_unused_result)) uint32_t form_entries_inset(SdkNode node);
__attribute__((warn_unused_result)) SdkSize form_entries_measure(SdkNode node, SdkSize max);
void form_entries_paint(SdkNode node, SdkPoint point, SdkSize size, const FormDayMarks *marks);
__attribute__((warn_unused_result)) uint32_t form_entries_hit(SdkNode node, const FormDayMarks *marks, SdkPoint where);

enum {
    form_when_bytes = 16,
    form_when_minutes_day = 1440,
    form_when_default_minutes = 540,
    form_when_default_step = 15,
    form_when_time_none = 2047,
    form_when_bounds_shift = 16,
    form_when_wide_min = 480,
    form_when_hit_field = 3,
    form_when_time_hit_base = 0x200000,
    form_when_time_row_base = 100,
    form_when_title_row = 97,
    form_when_value_row = 98,
    form_when_listbox_row = 99,
    form_when_time_inset = 4,
    form_when_word_last = 0,
    form_when_word_time = 1,
    form_when_word_held = 2,
    form_when_serial_shift = 12,
    form_when_has_time_bit = 0x800,
    form_when_minute_mask = 0x7FF,
    form_when_field_mask = 0x1FF,
    form_when_scroll_shift = 9,
    form_when_time_unset = 511,
    form_when_in_times = 0x100000,
    form_when_held_field = 0x200000,
    form_when_held_previous = 0x400000,
    form_when_held_next = 0x800000,
    form_when_held_day = 0x1000000,
    form_when_held_time = 0x2000000,
    form_when_local_open = 0x4000000,
    form_when_was_focused = 0x8000000,
    form_when_keep_flags = form_when_in_times | form_when_local_open | form_when_was_focused,
    form_when_step_mask = 0x3F,
    form_when_extra_shift = 6,
    form_when_extra_at_shift = 17,
    form_when_kept = form_serial_mask | form_when_keep_flags
};

#define form_when_serial(moment) ((moment) >> form_when_serial_shift)
#define form_when_has_time(moment) (((moment) & form_when_has_time_bit) != 0)
#define form_when_minutes(moment) ((moment) & form_when_minute_mask)
#define form_when_rule_step(rule) ((rule)->packed & form_when_step_mask)
#define form_when_rule_extra(rule) (((rule)->packed >> form_when_extra_shift) & form_when_minute_mask)
#define form_when_rule_extra_at(rule) (((rule)->packed >> form_when_extra_at_shift) & form_when_field_mask)
#define form_when_time_cursor(node) (sdk_word((node), form_when_word_time) & form_when_field_mask)
#define form_when_time_scroll(node) (sdk_word((node), form_when_word_time) >> form_when_scroll_shift & form_when_field_mask)
#define form_when_kept_hit(node) (sdk_word((node), form_when_word_held) & form_serial_mask)

typedef struct {
    uint32_t least;
    uint32_t most;
    uint32_t packed;
} WhenRule;

typedef struct {
    uint16_t panel_width;
    uint16_t panel_height;
    uint16_t month_width;
    uint16_t month_height;
    uint16_t time_left;
    uint16_t time_top;
    uint16_t time_width;
    uint16_t time_height;
    uint16_t time_row_height;
    uint16_t time_shown;
    bool beside;
    bool has_time;
} WhenLayout;

typedef struct {
    SdkNode node;
    uint32_t value;
    WhenRule rule;
    WhenLayout layout;
} WhenView;

__attribute__((warn_unused_result)) bool form_when_with_time(SdkNode node);
__attribute__((warn_unused_result)) bool form_when_two_lines(SdkNode node, uint32_t width);
__attribute__((warn_unused_result)) uint32_t form_when_field_height(SdkNode node, uint32_t width);
__attribute__((warn_unused_result)) bool form_when_disabled(SdkNode node);
__attribute__((warn_unused_result)) bool form_when_open(SdkNode node);
__attribute__((warn_unused_result)) uint32_t form_when_pack(uint32_t serial, uint32_t minutes, bool has_time);
__attribute__((warn_unused_result)) uint32_t form_when_read(SdkNode node, uint32_t slot, bool mark_unshown);
void form_when_rule(SdkNode node, uint32_t value, WhenRule *out);
void form_when_scratch_iso(uint32_t moment, bool with_time);
void form_when_scratch_words(uint32_t moment, bool with_time);
void form_when_scratch_time(uint32_t minutes);
__attribute__((warn_unused_result)) uint32_t form_when_time_count(const WhenRule *rule);
__attribute__((warn_unused_result)) uint32_t form_when_time_at(uint32_t index, const WhenRule *rule);
__attribute__((warn_unused_result)) uint32_t form_when_time_index(uint32_t minutes, const WhenRule *rule);
__attribute__((warn_unused_result)) bool form_when_day_allowed(uint32_t serial, const WhenRule *rule);
__attribute__((warn_unused_result)) bool form_when_moment_allowed(uint32_t serial, uint32_t minutes, const WhenRule *rule);
__attribute__((warn_unused_result)) uint32_t form_when_time_scan(uint32_t serial, uint32_t preferred, const WhenRule *rule);
__attribute__((warn_unused_result)) uint32_t form_when_base_serial(SdkNode node, uint32_t value, uint32_t least);

void form_when_sync(SdkNode node, uint32_t value);
__attribute__((warn_unused_result)) uint32_t form_when_cursor(SdkNode node, uint32_t value, uint32_t least);
void form_when_set_time_cursor(SdkNode node, uint32_t index, uint32_t scroll);
void form_when_set_time_scroll(SdkNode node, uint32_t scroll);
void form_when_set_kept_hit(SdkNode node, uint32_t hit);
void form_when_set_open(SdkNode node, bool open, uint32_t value);
__attribute__((warn_unused_result)) bool form_when_stays_open(SdkNode node, uint32_t value);
void form_when_layout(SdkNode node, uint32_t width, WhenLayout *out);
__attribute__((warn_unused_result)) uint32_t form_when_time_first(SdkNode node, const WhenLayout *layout, const WhenRule *rule,
                                                                  uint32_t value);
__attribute__((warn_unused_result)) uint32_t form_when_keep_visible(uint32_t index, uint32_t scroll, uint32_t shown, uint32_t total);
__attribute__((warn_unused_result)) uint32_t form_when_hit(const WhenView *view, const FormDayMarks *marks, SdkPoint where);

void form_when_constrain(SdkNode node, SdkSize max);
__attribute__((warn_unused_result)) SdkSize form_when_measure(SdkNode node, SdkSize max);
void form_when_paint(SdkNode node, SdkPoint point, SdkSize size);
__attribute__((warn_unused_result)) uint32_t form_when_event(SdkNode node, uint32_t kind, uint32_t argument);
void form_when_marks_for(SdkNode node, uint32_t value, const WhenRule *rule, FormDayMarks *marks);

#endif
