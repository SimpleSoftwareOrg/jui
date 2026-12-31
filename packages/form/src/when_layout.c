#include "parts.h"

enum {
    when_false_len = 5,
    when_hour_minutes = 60,
    when_hours_day = 24,
    when_hour_at = 11,
    when_minute_at = 14,
    when_year_digits = 4,
    when_weekday_letters = 3,
    when_step_5 = 5,
    when_step_10 = 10,
    when_step_30 = 30,
    when_step_60 = 60,
    when_fallback_year = 2027,
    when_time_width_min = 84,
    when_time_rows_narrow = 4,
    when_sample_minutes = 540
};

bool form_when_with_time(SdkNode node) {
    return sdk_number(node, form_when_input_time) != 0 || sdk_text_length(node, form_when_input_time) != when_false_len;
}

bool form_when_disabled(SdkNode node) {
    return sdk_number(node, form_when_input_disabled) != 0;
}

bool form_when_open(SdkNode node) {
    bool raw = sdk_number(node, form_when_input_open) != 0;
    if (sdk_writes(node, form_when_input_open) != 0) {
        return raw;
    }
    return raw != ((sdk_state(node) & form_when_local_open) != 0);
}

static uint32_t step_of(SdkNode node) {
    int32_t value = sdk_number(node, form_when_input_step);
    bool valid = value == when_step_5 || value == when_step_10 || value == form_when_default_step || value == when_step_30 || value == when_step_60;
    return valid ? (uint32_t)value : form_when_default_step;
}

uint32_t form_when_pack(uint32_t serial, uint32_t minutes, bool has_time) {
    return serial == 0 ? 0 : serial << form_when_serial_shift | (has_time ? form_when_has_time_bit : 0) | (minutes & form_when_minute_mask);
}

static uint16_t short_of(uint32_t value) {
    return form_less(value, UINT16_MAX) & UINT16_MAX;
}

static uint32_t read_pair(const uint8_t *text) {
    uint32_t high = (uint32_t)text[0] - '0', low = (uint32_t)text[1] - '0';
    return high < form_decimal && low < form_decimal ? high * form_decimal + low : UINT32_MAX;
}

static uint32_t read_time_part(uint32_t serial, const uint8_t *text) {
    if (serial == 0 || text[form_date_bytes] != 'T' || text[when_minute_at - 1] != ':') {
        return 0;
    }
    uint32_t hour = read_pair(text + when_hour_at);
    uint32_t minute = read_pair(text + when_minute_at);
    return hour < when_hours_day && minute < when_hour_minutes ? form_when_pack(serial, hour * when_hour_minutes + minute, true) : 0;
}

static uint32_t read_moment(uint32_t serial, uint32_t full, const uint8_t *text) {
    if (full == form_date_bytes) {
        return form_when_pack(serial, 0, false);
    }
    return full == form_when_bytes ? read_time_part(serial, text) : 0;
}

static uint32_t mark_invalid(SdkNode node, bool mark_unshown) {
    if (mark_unshown) {
        sdk_unshown(node);
    }
    return 0;
}

uint32_t form_when_read(SdkNode node, uint32_t slot, bool mark_unshown) {
    uint8_t text[form_when_bytes];
    uint32_t full = sdk_text_length(node, slot);
    if (full == 0) {
        return 0;
    }
    if (full != form_date_bytes && full != form_when_bytes) {
        return mark_invalid(node, mark_unshown);
    }
    FormDate date = {0, 0, 0};
    uint32_t used = form_read_text(node, slot, text, form_when_bytes);
    uint32_t serial = form_date_parse(text, form_less(used, form_date_bytes), &date) && date.year > 0 ? form_serial(date) : 0;
    uint32_t moment = serial > form_serial_mask ? 0 : read_moment(serial, full, text);
    return moment != 0 ? moment : mark_invalid(node, mark_unshown);
}

void form_when_rule(SdkNode node, uint32_t value, WhenRule *out) {
    uint32_t step = step_of(node);
    uint32_t minutes = form_when_minutes(value);
    uint32_t extra = value != 0 && form_when_has_time(value) && minutes % step != 0 ? minutes : form_when_time_none;
    uint32_t extra_at = extra < form_when_minutes_day ? extra / step + 1 : form_when_time_unset;
    out->least = form_when_read(node, form_when_input_min, true);
    out->most = form_when_read(node, form_when_input_max, true);
    out->packed = step | extra << form_when_extra_shift | extra_at << form_when_extra_at_shift;
}

static void put_pair(uint32_t value) {
    (void)sdk_scratch_put('0' + value / form_decimal);
    (void)sdk_scratch_put('0' + value % form_decimal);
}

static void put_time(uint32_t minutes) {
    put_pair(minutes / when_hour_minutes);
    (void)sdk_scratch_put(':');
    put_pair(minutes % when_hour_minutes);
}

void form_when_scratch_iso(uint32_t moment, bool with_time) {
    form_scratch_date(form_when_serial(moment));
    if (with_time) {
        (void)sdk_scratch_put('T');
        put_time(form_when_minutes(moment));
    }
}

void form_when_scratch_time(uint32_t minutes) {
    sdk_scratch_clear();
    put_time(minutes);
}

void form_when_scratch_words(uint32_t moment, bool with_time) {
    uint8_t text[form_date_bytes];
    FormDate date = form_date_of(form_when_serial(moment));
    (void)form_date_format(date, text);
    sdk_scratch_clear();
    form_put_weekday(form_weekday(date), when_weekday_letters);
    (void)sdk_scratch_put(' ');
    form_entry_put_decimal(date.day);
    (void)sdk_scratch_put(' ');
    form_put_month(date.month);
    (void)sdk_scratch_put(' ');
    form_put_bytes(text, when_year_digits);
    if (with_time && form_when_has_time(moment)) {
        form_entry_put_comma();
        put_time(form_when_minutes(moment));
    }
}

bool form_when_two_lines(SdkNode node, uint32_t width) {
    uint32_t value = form_when_read(node, form_when_input_value, false);
    if (!form_when_has_time(value) || !form_when_with_time(node)) {
        return false;
    }
    form_when_scratch_words(value, true);
    uint32_t taken = sdk_token(sdk_token_control_padding) * form_halves + sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap);
    return sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_body, sdk_pack_mask)) + taken > width;
}

uint32_t form_when_field_height(SdkNode node, uint32_t width) {
    return form_field_height(node, form_when_input_label) + (form_when_two_lines(node, width) ? sdk_token(sdk_token_line_height_body) : 0);
}

uint32_t form_when_time_count(const WhenRule *rule) {
    return form_when_minutes_day / form_when_rule_step(rule) + (form_when_rule_extra_at(rule) != form_when_time_unset ? 1u : 0u);
}

uint32_t form_when_time_at(uint32_t index, const WhenRule *rule) {
    uint32_t place = form_when_rule_extra_at(rule);
    return index == place ? form_when_rule_extra(rule) : (index > place ? index - 1 : index) * form_when_rule_step(rule);
}

uint32_t form_when_time_index(uint32_t minutes, const WhenRule *rule) {
    uint32_t base = minutes / form_when_rule_step(rule);
    uint32_t place = form_when_rule_extra_at(rule);
    return minutes == form_when_rule_extra(rule) ? place : (base >= place ? base + 1 : base);
}

bool form_when_day_allowed(uint32_t serial, const WhenRule *rule) {
    uint32_t low = form_when_serial(rule->least);
    uint32_t high = form_when_serial(rule->most);
    return (low == 0 || serial >= low) && (high == 0 || serial <= high);
}

static void moment_bounds(const WhenRule *rule, uint32_t *low, uint32_t *high) {
    uint32_t low_day = form_when_serial(rule->least);
    uint32_t high_day = form_when_serial(rule->most);
    *low = low_day == 0 ? 0 : (rule->least & ~(uint32_t)form_when_has_time_bit);
    uint32_t most_min = form_when_has_time(rule->most) ? form_when_minutes(rule->most) : form_when_minutes_day;
    *high = high_day == 0 ? UINT32_MAX : (high_day << form_when_serial_shift | most_min);
}

bool form_when_moment_allowed(uint32_t serial, uint32_t minutes, const WhenRule *rule) {
    uint32_t low = 0, high = 0;
    moment_bounds(rule, &low, &high);
    uint32_t key = (serial << form_when_serial_shift) | minutes;
    return key >= low && key <= high;
}

uint32_t form_when_time_scan(uint32_t serial, uint32_t preferred, const WhenRule *rule) {
    uint32_t low = 0, high = 0, first = form_when_time_none, last = 0, fallback = form_when_time_none;
    moment_bounds(rule, &low, &high);
    for (uint32_t i = 0, count = form_when_time_count(rule); i < count; i++) {
        uint32_t minutes = form_when_time_at(i, rule);
        uint32_t key = (serial << form_when_serial_shift) | minutes;
        if (key < low || key > high) {
            continue;
        }
        if (preferred != form_when_time_none && minutes >= preferred) {
            return minutes;
        }
        first = first == form_when_time_none ? i : first;
        last = i;
        fallback = minutes;
    }
    return preferred != form_when_time_none ? fallback : (first == form_when_time_none ? UINT32_MAX : first | last << form_when_bounds_shift);
}

uint32_t form_when_base_serial(SdkNode node, uint32_t value, uint32_t least) {
    if (value != 0) {
        return form_when_serial(value);
    }
    uint32_t today = form_when_serial(form_when_read(node, form_when_input_today, true));
    uint32_t low = form_when_serial(least);
    uint32_t high = form_when_serial(form_when_read(node, form_when_input_max, true));
    uint32_t day = today != 0 ? today : (low != 0 ? low : form_serial((FormDate){when_fallback_year, 1, 1}));
    day = high != 0 ? form_less(day, high) : day;
    return low != 0 ? form_more(day, low) : day;
}

void form_when_sync(SdkNode node, uint32_t value) {
    if (sdk_word(node, form_when_word_last) == value) {
        return;
    }
    (void)sdk_set_word(node, form_when_word_last, value);
    sdk_set_state(node, sdk_state(node) & form_when_keep_flags);
    form_when_set_time_cursor(node, form_when_time_unset, form_when_time_unset);
}

uint32_t form_when_cursor(SdkNode node, uint32_t value, uint32_t least) {
    uint32_t moved = sdk_state(node) & form_serial_mask;
    return moved != 0 ? moved : form_when_base_serial(node, value, least);
}

void form_when_set_time_cursor(SdkNode node, uint32_t index, uint32_t scroll) {
    (void)sdk_set_word(node, form_when_word_time, (index & form_when_field_mask) | (scroll & form_when_field_mask) << form_when_scroll_shift);
}

void form_when_set_time_scroll(SdkNode node, uint32_t scroll) {
    form_when_set_time_cursor(node, form_when_time_cursor(node), scroll);
}

void form_when_set_kept_hit(SdkNode node, uint32_t hit) {
    (void)sdk_set_word(node, form_when_word_held, hit);
}

void form_when_set_open(SdkNode node, bool open, uint32_t value) {
    uint32_t next = 0;
    if (sdk_writes(node, form_when_input_open) != 0) {
        sdk_history_quiet(node);
        sdk_write_flag(node, form_when_input_open, open ? 1 : 0);
    } else if ((sdk_number(node, form_when_input_open) != 0) != open) {
        next = form_when_local_open;
    }
    sdk_set_state(node, next);
    (void)sdk_set_word(node, form_when_word_last, value);
    form_when_set_time_cursor(node, form_when_time_unset, form_when_time_unset);
}

bool form_when_stays_open(SdkNode node, uint32_t value) {
    bool open = form_when_open(node), focused = sdk_focused(node) != 0;
    uint32_t state = sdk_state(node);
    bool saw = (state & form_when_was_focused) != 0;
    bool fixed = sdk_writes(node, form_when_input_open) == 0 && sdk_number(node, form_when_input_open) != 0;
    if (open && !focused && saw && !fixed) {
        form_when_set_open(node, false, value);
        return form_when_open(node);
    }
    if (open && focused != saw) {
        sdk_set_state(node, focused ? state | form_when_was_focused : state & ~(uint32_t)form_when_was_focused);
    }
    return open;
}

static uint32_t time_column_width(SdkNode node) {
    form_when_scratch_time(when_sample_minutes);
    uint32_t text = sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_body, 0));
    return form_more(when_time_width_min, text + sdk_token(sdk_token_control_padding) * form_halves + form_when_time_inset * form_halves + sdk_scroll_room());
}

static uint32_t beside_time_width(SdkNode node, uint32_t width, uint32_t taken) {
    uint32_t room = width > taken ? width - taken : 0;
    return form_less(time_column_width(node), room);
}

void form_when_layout(SdkNode node, uint32_t width, WhenLayout *out) {
    uint32_t gap = sdk_token(sdk_token_gap), thick = form_divider_thick(), div_end = form_centered(gap, thick) + thick;
    SdkSize month = form_month_size(width);
    uint32_t month_w = sdk_width(month), month_h = sdk_height(month);
    uint32_t row_h = form_month_row_height();
    bool has_time = form_when_with_time(node), beside = has_time && width >= form_when_wide_min;
    uint32_t time_w = beside ? beside_time_width(node, width, month_w + div_end) : month_w;
    uint32_t shown = beside ? form_more(month_h / row_h, 1) : when_time_rows_narrow;
    uint32_t time_h = has_time ? shown * row_h : 0, panel_h = beside || !has_time ? month_h : month_h + gap + time_h;
    *out = (WhenLayout){
        .panel_width = short_of(month_w + (beside ? div_end + time_w : 0)), .panel_height = short_of(panel_h),
        .month_width = short_of(month_w), .month_height = short_of(month_h),
        .time_left = short_of(beside ? month_w + div_end : 0), .time_top = short_of(beside ? 0 : month_h + gap),
        .time_width = short_of(time_w), .time_height = short_of(time_h),
        .time_row_height = short_of(row_h), .time_shown = short_of(shown), .beside = beside, .has_time = has_time
    };
}

uint32_t form_when_keep_visible(uint32_t index, uint32_t scroll, uint32_t shown, uint32_t total) {
    uint32_t max_first = total > shown ? total - shown : 0;
    uint32_t next = index < scroll ? index : (index >= scroll + shown ? index + 1 - shown : scroll);
    return form_less(next, max_first);
}

uint32_t form_when_time_first(SdkNode node, const WhenLayout *layout, const WhenRule *rule, uint32_t value) {
    uint32_t total = form_when_time_count(rule);
    uint32_t max_first = total > layout->time_shown ? total - layout->time_shown : 0;
    uint32_t saved = form_when_time_scroll(node);
    if (saved != form_when_time_unset) {
        return form_less(saved, max_first);
    }
    uint32_t minutes = value != 0 && form_when_has_time(value) ? form_when_minutes(value)
                       : form_when_time_scan(form_when_cursor(node, value, rule->least), form_when_default_minutes, rule);
    uint32_t target = form_when_time_index(minutes == form_when_time_none ? form_when_default_minutes : minutes, rule);
    uint32_t half = layout->time_shown / form_halves;
    return form_less(target > half ? target - half : 0, max_first);
}

static bool inside_times(const WhenLayout *layout, uint32_t left, uint32_t top) {
    return layout->has_time && left >= layout->time_left && left < layout->time_left + layout->time_width &&
           top >= layout->time_top && top < layout->time_top + layout->time_height;
}

uint32_t form_when_hit(const WhenView *view, const FormDayMarks *marks, SdkPoint where) {
    const WhenLayout *layout = &view->layout;
    uint32_t left = sdk_left(where), top = sdk_top(where);
    if (left < layout->month_width && top < layout->month_height) {
        return form_month_hit(marks, where);
    }
    if (inside_times(layout, left, top)) {
        uint32_t row = form_when_time_first(view->node, layout, &view->rule, view->value) + (top - layout->time_top) / layout->time_row_height;
        return row < form_when_time_count(&view->rule) ? form_when_time_hit_base + row : form_hit_none;
    }
    return form_hit_none;
}
