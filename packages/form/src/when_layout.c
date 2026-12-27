#include "parts.h"

enum {
    when_false_len = 5,
    when_hour_minutes = 60,
    when_hours_day = 24,
    when_hour_at = 11,
    when_minute_at = 14,
    when_year_digits = 4,
    when_month_at = 5,
    when_day_at = 8,
    when_century = 100,
    when_weekday_letters = 3,
    when_step_5 = 5,
    when_step_10 = 10,
    when_step_30 = 30,
    when_step_60 = 60,
    when_fallback_year = 2027,
    when_time_width_min = 84,
    when_time_rows_sheet = 4,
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

static uint32_t read_digits(SdkNode node, uint32_t slot, uint32_t from, uint32_t count) {
    uint32_t value = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t byte = sdk_text_byte(node, slot, from + i);
        if (byte < '0' || byte > '9') {
            return UINT32_MAX;
        }
        value = value * form_decimal + (byte - '0');
    }
    return value;
}

static bool valid_day(uint32_t year, uint32_t month, uint32_t day) {
    bool year_ok = year > 0 && year != UINT32_MAX;
    bool month_ok = month >= 1 && month <= form_year_months;
    return year_ok && month_ok && day >= 1 && day <= form_days_in_month(year, month);
}

static uint32_t parse_serial(SdkNode node, uint32_t slot) {
    bool dashes = sdk_text_byte(node, slot, when_year_digits) == '-' && sdk_text_byte(node, slot, when_day_at - 1) == '-';
    if (!dashes) {
        return 0;
    }
    uint32_t year = read_digits(node, slot, 0, when_year_digits);
    uint32_t month = read_digits(node, slot, when_month_at, form_halves);
    uint32_t day = read_digits(node, slot, when_day_at, form_halves);
    return valid_day(year, month, day) ? form_serial((FormDate){year, month, day}) : 0;
}

static uint32_t parse_clock_at(SdkNode node, uint32_t slot, uint32_t serial) {
    bool seps = sdk_text_byte(node, slot, form_date_bytes) == 'T' && sdk_text_byte(node, slot, when_minute_at - 1) == ':';
    if (!seps) {
        return 0;
    }
    uint32_t hour = read_digits(node, slot, when_hour_at, form_halves);
    uint32_t minute = read_digits(node, slot, when_minute_at, form_halves);
    return hour < when_hours_day && minute < when_hour_minutes ? form_when_pack(serial, hour * when_hour_minutes + minute, true) : 0;
}

uint32_t form_when_read(SdkNode node, uint32_t slot, bool mark_unshown) {
    uint32_t full = sdk_text_length(node, slot);
    if (full == 0) {
        return 0;
    }
    uint32_t serial = full == form_date_bytes || full == form_when_bytes ? parse_serial(node, slot) : 0;
    uint32_t moment = serial == 0 ? 0 : (full == form_date_bytes ? form_when_pack(serial, 0, false) : parse_clock_at(node, slot, serial));
    if (moment == 0 && mark_unshown) {
        sdk_unshown(node);
    }
    return moment;
}

void form_when_rule(SdkNode node, uint32_t value, WhenRule *out) {
    uint32_t step = step_of(node);
    uint32_t minutes = form_when_minutes(value);
    out->least = form_when_read(node, form_when_input_min, true);
    out->most = form_when_read(node, form_when_input_max, true);
    out->step = short_of(step);
    out->extra = short_of(value != 0 && form_when_has_time(value) && minutes % step != 0 ? minutes : form_when_time_none);
}

static void put_pair(uint32_t value) {
    (void)sdk_scratch_put('0' + value / form_decimal % form_decimal);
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
    FormDate date = form_date_of(form_when_serial(moment));
    sdk_scratch_clear();
    form_put_weekday(form_weekday(date), when_weekday_letters);
    (void)sdk_scratch_put(' ');
    form_entry_put_decimal(date.day);
    (void)sdk_scratch_put(' ');
    form_put_month(date.month);
    (void)sdk_scratch_put(' ');
    put_pair(date.year / when_century);
    put_pair(date.year % when_century);
    if (with_time && form_when_has_time(moment)) {
        form_entry_put_comma();
        put_time(form_when_minutes(moment));
    }
}

static bool has_extra(uint32_t step, uint32_t extra) {
    return extra < form_when_minutes_day && extra % step != 0;
}

uint32_t form_when_time_count(uint32_t step, uint32_t extra) {
    return form_when_minutes_day / step + (has_extra(step, extra) ? 1u : 0u);
}

uint32_t form_when_time_at(uint32_t index, uint32_t step, uint32_t extra) {
    if (!has_extra(step, extra)) {
        return index * step;
    }
    uint32_t place = extra / step + 1;
    return index == place ? extra : (index > place ? index - 1 : index) * step;
}

uint32_t form_when_time_index(uint32_t minutes, uint32_t step, uint32_t extra) {
    uint32_t base = minutes / step;
    if (!has_extra(step, extra)) {
        return base;
    }
    uint32_t place = extra / step + 1;
    return minutes == extra ? place : (base >= place ? base + 1 : base);
}

bool form_when_day_allowed(uint32_t serial, const WhenRule *rule) {
    uint32_t low = form_when_serial(rule->least);
    uint32_t high = form_when_serial(rule->most);
    return (low == 0 || serial >= low) && (high == 0 || serial <= high);
}

bool form_when_moment_allowed(uint32_t serial, uint32_t minutes, const WhenRule *rule) {
    uint32_t low_day = form_when_serial(rule->least);
    uint32_t high_day = form_when_serial(rule->most);
    bool low = low_day == 0 || serial > low_day || (serial == low_day && (!form_when_has_time(rule->least) || minutes >= form_when_minutes(rule->least)));
    bool high = high_day == 0 || serial < high_day || (serial == high_day && (!form_when_has_time(rule->most) || minutes <= form_when_minutes(rule->most)));
    return low && high;
}

uint32_t form_when_time_bounds(uint32_t serial, const WhenRule *rule) {
    uint32_t count = form_when_time_count(rule->step, rule->extra);
    uint32_t first = form_when_time_none;
    uint32_t last = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (form_when_moment_allowed(serial, form_when_time_at(i, rule->step, rule->extra), rule)) {
            first = first == form_when_time_none ? i : first;
            last = i;
        }
    }
    return first == form_when_time_none ? UINT32_MAX : first | last << form_when_bounds_shift;
}

uint32_t form_when_pick_minutes(uint32_t serial, uint32_t preferred, const WhenRule *rule) {
    uint32_t count = form_when_time_count(rule->step, rule->extra);
    uint32_t fallback = form_when_time_none;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t minutes = form_when_time_at(i, rule->step, rule->extra);
        if (form_when_moment_allowed(serial, minutes, rule)) {
            if (minutes >= preferred) {
                return minutes;
            }
            fallback = minutes;
        }
    }
    return fallback;
}

uint32_t form_when_base_serial(SdkNode node, uint32_t value, uint32_t least) {
    if (value != 0) {
        return form_when_serial(value);
    }
    uint32_t today = form_when_read(node, form_when_input_today, true);
    uint32_t fallback = today != 0 ? today : least;
    return fallback != 0 ? form_when_serial(fallback) : form_serial((FormDate){when_fallback_year, 1, 1});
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
    uint32_t high = sdk_word(node, form_when_word_held) & ~(uint32_t)form_serial_mask;
    (void)sdk_set_word(node, form_when_word_held, high | (hit & form_serial_mask));
}

void form_when_set_sheet_scroll(SdkNode node, uint32_t scroll) {
    uint32_t low = sdk_word(node, form_when_word_held) & form_serial_mask;
    (void)sdk_set_word(node, form_when_word_held, low | (scroll & form_when_sheet_scroll_mask) << form_when_sheet_scroll_shift);
}

void form_when_set_open(SdkNode node, bool open, uint32_t value) {
    uint32_t next = open ? 0 : (sdk_state(node) & form_when_sheet_bit);
    if (sdk_writes(node, form_when_input_open) != 0) {
        sdk_write_flag(node, form_when_input_open, open ? 1 : 0);
    } else if ((sdk_number(node, form_when_input_open) != 0) != open) {
        next |= form_when_local_open;
    }
    sdk_set_state(node, next);
    (void)sdk_set_word(node, form_when_word_last, value);
    form_when_set_time_cursor(node, form_when_time_unset, form_when_time_unset);
    form_when_set_sheet_scroll(node, 0);
}

uint32_t form_when_field_height(SdkNode node) {
    return form_field_line(node, form_when_input_label) + sdk_token(sdk_token_control_height);
}

static uint32_t time_column_width(SdkNode node) {
    form_when_scratch_time(when_sample_minutes);
    uint32_t text = sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_body, 0));
    return form_more(when_time_width_min, text + sdk_token(sdk_token_control_padding) * form_halves + sdk_scroll_room());
}

static void fill_sheet(SdkNode node, SdkSize area, uint32_t pad, WhenLayout *out) {
    uint32_t gap = sdk_token(sdk_token_gap), width = sdk_width(area);
    uint32_t inner = width > pad * form_halves ? width - pad * form_halves : width;
    uint32_t time_h = out->has_time ? when_time_rows_sheet * out->time_row_height : 0;
    uint32_t total = pad * form_halves + out->month_height + (out->has_time ? gap + time_h : 0);
    uint32_t room = sdk_height(area) > form_when_scrim_min ? sdk_height(area) - form_when_scrim_min : sdk_height(area);
    out->scrolls = total > room;
    out->panel_width = short_of(width);
    out->content_height = short_of(total);
    out->panel_height = short_of(out->scrolls ? room : total);
    out->panel_top = short_of(sdk_height(area) - out->panel_height);
    out->month_left = short_of(form_centered(width, out->month_width));
    out->month_top = short_of(out->panel_top + pad);
    out->time_left = short_of(pad);
    out->time_width = short_of(inner);
    out->time_top = short_of(out->month_top + out->month_height + gap);
    out->time_shown = when_time_rows_sheet;
    out->time_height = short_of(time_h);
    out->scroll_offset = short_of(out->scrolls ? form_less(form_when_sheet_scroll(node), total - room) : 0);
}

static void fill_desktop(SdkNode node, uint32_t width, WhenLayout *out) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t month_w = out->month_width;
    uint32_t month_h = out->month_height;
    uint32_t time_w = out->has_time ? form_less(time_column_width(node), width > month_w + gap ? width - month_w - gap : 0) : 0;
    out->beside = out->has_time && width >= form_when_wide_min;
    out->panel_top = short_of(out->field_height + gap);
    out->month_top = out->panel_top;
    out->time_top = out->panel_top;
    out->panel_width = short_of(out->beside ? month_w + gap + time_w : month_w);
    out->panel_height = short_of(month_h);
    out->content_height = short_of(month_h);
    out->time_left = short_of(out->beside ? month_w + gap : 0);
    out->time_width = short_of(out->beside ? time_w : month_w);
    out->time_shown = short_of(form_more(month_h / out->time_row_height, 1));
    out->time_height = short_of(out->time_shown * out->time_row_height);
}

void form_when_layout(SdkNode node, SdkSize area, bool sheet, WhenLayout *out) {
    uint32_t width = sdk_width(area);
    uint32_t pad = sheet ? sdk_token(sdk_token_padding) : 0;
    SdkSize month = form_month_size(width > pad * form_halves ? width - pad * form_halves : width);
    *out = (WhenLayout){.field_height = short_of(form_when_field_height(node)), .month_width = short_of(sdk_width(month)),
                        .month_height = short_of(sdk_height(month)), .time_row_height = short_of(form_month_row_height()),
                        .sheet = sheet, .has_time = form_when_with_time(node)};
    if (sheet) {
        fill_sheet(node, area, pad, out);
        return;
    }
    fill_desktop(node, width, out);
}

uint32_t form_when_keep_visible(uint32_t index, uint32_t scroll, uint32_t shown, uint32_t total) {
    uint32_t max_first = total > shown ? total - shown : 0;
    uint32_t next = index < scroll ? index : (index >= scroll + shown ? index + 1 - shown : scroll);
    return form_less(next, max_first);
}

uint32_t form_when_time_first(SdkNode node, const WhenLayout *layout, const WhenRule *rule, uint32_t value) {
    uint32_t total = form_when_time_count(rule->step, rule->extra);
    uint32_t max_first = total > layout->time_shown ? total - layout->time_shown : 0;
    uint32_t saved = form_when_time_scroll(node);
    if (saved != form_when_time_unset) {
        return form_less(saved, max_first);
    }
    uint32_t minutes = value != 0 && form_when_has_time(value) ? form_when_minutes(value)
                       : form_when_pick_minutes(form_when_cursor(node, value, rule->least), form_when_default_minutes, rule);
    uint32_t target = form_when_time_index(minutes == form_when_time_none ? form_when_default_minutes : minutes, rule->step, rule->extra);
    uint32_t fit = layout->time_shown;
    if (layout->scrolls && layout->scroll_offset == 0 && layout->time_top < layout->panel_top + layout->panel_height) {
        fit = form_less(fit, form_more((layout->panel_top + layout->panel_height - layout->time_top) / layout->time_row_height, 1));
    }
    return form_less(target > fit / form_halves ? target - fit / form_halves : 0, max_first);
}

static bool inside_box(SdkPoint where, FormBox box) {
    uint32_t left = sdk_left(box.point);
    uint32_t top = sdk_top(box.point);
    return sdk_left(where) >= left && sdk_left(where) < left + sdk_width(box.size) && sdk_top(where) >= top && sdk_top(where) < top + sdk_height(box.size);
}

uint32_t form_when_hit(const WhenView *view, const FormDayMarks *marks, SdkPoint where) {
    const WhenLayout *layout = &view->layout;
    if (!layout->sheet && sdk_top(where) < layout->field_height) {
        return form_when_hit_field;
    }
    SdkPoint shifted = sdk_point(sdk_left(where), sdk_top(where) + layout->scroll_offset);
    FormBox month = {sdk_point(layout->month_left, layout->month_top), sdk_size(layout->month_width, layout->month_height)};
    if (inside_box(shifted, month)) {
        return form_month_hit(marks, sdk_point(sdk_left(where) - layout->month_left, sdk_top(shifted) - layout->month_top));
    }
    FormBox times = {sdk_point(layout->time_left, layout->time_top), sdk_size(layout->time_width, layout->time_height)};
    if (layout->has_time && inside_box(shifted, times)) {
        uint32_t row = form_when_time_first(view->node, layout, &view->rule, view->value) + (sdk_top(shifted) - layout->time_top) / layout->time_row_height;
        return row < form_when_time_count(view->rule.step, view->rule.extra) ? form_when_time_hit_base + row : form_hit_none;
    }
    return form_hit_none;
}
