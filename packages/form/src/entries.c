#include "parts.h"

enum {
    wide_columns = 8, max_shown = 3, keep_more = 2, wide_pad = 2, icon_prev = 2, icon_next = 3,
    off_week = 36, off_today = 57, off_day = 59, off_more = 62, off_empty = 67, off_trouble = 82,
    off_needs = 89, off_tails = 98, len_today = 5, len_more = 5, len_empty = 15, len_trouble = 7,
    len_needs = 9, min_base = 36, min_wide_line = 24, sample_day = 28, cramp_pad = 4, short_len = 3,
    inv_bit = 1, main_bit = 2, dot_bit = 4, quarters = 4, nibble_shift = 4, nibble_mask = 15,
    byte_shift = 8, tail_len_bits = 0x352223, tail_len_mask = 7, wed_idx = 2, thu_idx = 3, sat_idx = 5,
    mid_tue = 0x73, mid_wed = 0x73656E, mid_thu = 0x7372, mid_sat = 0x7275, pill_pad = 2,
    pick_count_mask = 3, pick_inv_bit = 4, pick_shift = 3, pick_bits = 9, pick_mask = 0x1FF,
    half_months = 6, half_leads = 3, leads_lo = 0x200010, leads_hi = 0x006543,
    tails_lo = 0x003211, tails_hi = 0x556540, lead_chars_lo = 0x796572, lead_chars_hi = 0x6f7475,
    max_month_days = 31
};

static const uint8_t entry_words[112] = {
    'J','a','n','F','e','b','M','a','r','A','p','r','M','a','y','J','u','n',
    'J','u','l','A','u','g','S','e','p','O','c','t','N','o','v','D','e','c',
    'M','o','n','T','u','e','W','e','d','T','h','u','F','r','i','S','a','t','S','u','n',
    't','o','d','a','y',' ','m','o','r','e',
    'N','o','t','h','i','n','g',' ','p','l','a','n','n','e','d',
    't','r','o','u','b','l','e','n','e','e','d','s',' ','y','o','u',
    'u','a','r','c','h','i','l','s','t','e','m','b','e','r'
};

static uint16_t short_of(uint32_t value) { return form_less(value, UINT16_MAX) & UINT16_MAX; }
static uint8_t byte_of(uint32_t value) { return form_less(value, UINT8_MAX) & UINT8_MAX; }
static uint32_t week_h(const FormEntriesMetrics *metrics) {
    return form_more((uint32_t)metrics->line_caption + metrics->gap, min_base / form_halves + metrics->gap);
}
static uint32_t head_h(const FormEntriesMetrics *metrics) { return (uint32_t)metrics->line_body + metrics->gap; }
static uint32_t line_h(const FormEntriesMetrics *metrics) { return form_more(form_more(metrics->line_caption, metrics->sign) + wide_pad, min_wide_line); }
static uint32_t div_h(void) { return form_more(sdk_token(sdk_token_divider_thickness), 1); }

void form_entry_put_alert(bool is_error) {
    form_entry_put_slice(entry_words + (is_error ? off_trouble : off_needs), is_error ? len_trouble : len_needs);
}

static void put_month_full(uint32_t month) {
    uint32_t shift = (month % half_months) * nibble_shift;
    uint32_t lead = ((month < half_months ? leads_lo : leads_hi) >> shift) & nibble_mask;
    uint32_t tail = ((month < half_months ? tails_lo : tails_hi) >> shift) & nibble_mask;
    form_entry_put_slice(entry_words + month * short_len, short_len);
    if (lead != 0) {
        uint32_t chars = lead <= half_leads ? lead_chars_lo : lead_chars_hi;
        uint32_t idx = lead <= half_leads ? lead - 1 : lead - 1 - half_leads;
        (void)sdk_scratch_put(byte_of((chars >> (idx * byte_shift)) & UINT8_MAX));
    }
    if (tail != 0) {
        uint32_t off = off_tails + (tail - 1) * form_halves + (tail >= form_halves ? 1u : 0u);
        form_entry_put_slice(entry_words + off, (tail_len_bits >> ((tail - 1) * nibble_shift)) & tail_len_mask);
    }
    if (month <= 1) { (void)sdk_scratch_put('y'); }
}

static void scratch_heading(uint32_t serial) {
    FormDate date = form_date_of(serial);
    uint32_t day = form_weekday(date);
    uint32_t mid = day == 1 ? mid_tue : (day == wed_idx ? mid_wed : (day == thu_idx ? mid_thu : (day == sat_idx ? mid_sat : 0u)));
    sdk_scratch_clear();
    form_entry_put_slice(entry_words + off_week + day * short_len, short_len);
    for (; mid != 0; mid >>= byte_shift) { (void)sdk_scratch_put(byte_of(mid & UINT8_MAX)); }
    form_entry_put_slice(entry_words + off_day, short_len);
    (void)sdk_scratch_put(' '); form_entry_put_decimal(date.day); (void)sdk_scratch_put(' '); put_month_full(date.month - 1);
}

static bool has_entries(SdkNode node) {
    return sdk_number(node, form_calendar_view) != form_calendar_view_week &&
           sdk_number(node, form_calendar_mode) != form_calendar_mode_range && sdk_child_count(node) > 0;
}

bool form_entries_active(SdkNode node) {
    bool single = sdk_number(node, form_calendar_view) != form_calendar_view_week && sdk_number(node, form_calendar_mode) != form_calendar_mode_range;
    return single && (sdk_child_count(node) > 0 || form_serial_in(node, form_calendar_today) != 0);
}

uint32_t form_entries_column(SdkNode node, uint32_t width) {
    return has_entries(node) ? form_more(width / form_week_days, 1) : form_calendar_column(width);
}

uint32_t form_entries_inset(SdkNode node) {
    uint32_t width = sdk_width(sdk_child_size(node));
    return form_centered(width, form_entries_column(node, width) * form_week_days);
}

static uint32_t leading_of(uint32_t shown, uint32_t start) { return (form_weekday(form_date_of(shown)) + form_week_days - start) % form_week_days; }
static uint32_t month_days(uint32_t serial) { FormDate date = form_date_of(serial); return form_days_in_month(date.year, date.month); }
static bool cramped(uint32_t column) { return column < sdk_width(sdk_value_size(sample_day, 0, sdk_style_body)) + cramp_pad; }
static uint32_t number_h(uint32_t column) { return sdk_height(sdk_value_size(sample_day, 0, cramped(column) ? sdk_style_caption : sdk_style_body)); }
static uint32_t inner_of(uint32_t width, uint32_t gap) { return width > gap * form_halves ? width - gap * form_halves : 0; }

static bool has_earlier_main(SdkNode node, uint32_t limit, uint32_t serial) {
    for (uint32_t j = 0; serial != 0 && j < limit; j++) {
        if ((sdk_state(sdk_child(node, j)) & (form_serial_mask | form_entry_main_bit)) == (serial | form_entry_main_bit)) {
            return true;
        }
    }
    return false;
}

static void sync_children(SdkNode node, bool wide) {
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t len = sdk_text_length(child, form_calendar_entry_day);
        uint32_t serial = len == form_date_bytes ? form_serial_in(child, form_calendar_entry_day) : 0;
        if (len != 0 && serial == 0) { sdk_unshown(child); sdk_unshown(node); }
        bool is_main = serial != 0 && sdk_number(child, form_calendar_entry_main) != 0 && !has_earlier_main(node, i, serial);
        uint32_t next = serial | (is_main ? form_entry_main_bit : 0) | (wide ? form_entry_wide_bit : 0);
        if (sdk_state(child) != next) { sdk_set_state(child, next); }
    }
}

static uint32_t time_column_of(SdkNode node, uint32_t shown, uint32_t end, uint32_t width) {
    uint32_t widest = 0, style = sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t serial = sdk_state(child) & form_serial_mask;
        if (serial >= shown && serial <= end && sdk_text_length(child, form_calendar_entry_time) > 0) {
            widest = form_more(widest, sdk_width(sdk_text_size(child, form_calendar_entry_time, style, 0)));
        }
    }
    return form_less(widest, form_less(width / quarters, form_entry_time_max));
}

static void fill_grid_heights(uint32_t shown, FormEntriesMetrics *metrics) {
    uint32_t days = month_days(shown), num_h = number_h(metrics->column), top = metrics->gap / form_halves, wanted = metrics->title_height;
    if (metrics->entries_mode != 0) {
        wanted = metrics->wide != 0 ? top * form_halves + num_h + metrics->sign_gap + line_h(metrics) * max_shown
                 : (metrics->counts != 0 ? top + num_h + metrics->line_caption + metrics->bar_height + metrics->sign_gap * form_halves
                    : top * form_halves + num_h + metrics->sign_gap + form_more(metrics->sign, metrics->line_caption));
    }
    metrics->weeks = byte_of(metrics->entries_mode != 0 ? (leading_of(shown, metrics->start) + days + form_week_days - 1) / form_week_days : form_month_rows);
    metrics->day_height = short_of(form_more(wanted, metrics->title_height));
}

static void fill_metrics(SdkNode node, uint32_t width, uint32_t shown, FormEntriesMetrics *metrics) {
    form_entry_metrics(metrics);
    metrics->entries_mode = has_entries(node) ? 1 : 0;
    metrics->wide = metrics->entries_mode != 0 && width / form_week_days >= (uint32_t)metrics->body * wide_columns ? 1 : 0;
    metrics->column = short_of(form_entries_column(node, width));
    metrics->counts = metrics->entries_mode != 0 && metrics->wide == 0 &&
                      metrics->bar_width + ((uint32_t)metrics->sign + metrics->sign_gap) * form_halves > metrics->column ? 1 : 0;
    metrics->title_height = short_of(form_more(sdk_token(sdk_token_control_height), min_base));
    metrics->start = byte_of(form_week_start(node, form_calendar_first_day_of_week));
    fill_grid_heights(shown, metrics);
}

static uint32_t day_empty_step(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics, bool draw) {
    uint32_t inner = inner_of(cell->width, metrics->gap);
    uint32_t slot = sdk_text_length(node, form_calendar_empty_text) > 0 ? form_calendar_empty_text : sdk_ref_scratch;
    if (slot == sdk_ref_scratch) { sdk_scratch_clear(); form_entry_put_slice(entry_words + off_empty, len_empty); }
    if (draw) {
        sdk_text_draw_width(node, slot, sdk_point(sdk_left(cell->point) + metrics->gap, sdk_top(cell->point) + metrics->gap / form_halves),
                            sdk_style_body | sdk_tone_quiet << sdk_text_tone_shift | inner << sdk_text_width_shift);
    }
    return sdk_top(cell->point) + form_text_lines(node, slot, sdk_style_body, inner) + (metrics->gap / form_halves) * form_halves;
}

static uint32_t day_rows_step(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics, uint32_t entries) {
    uint32_t top = sdk_top(cell->point), thick = div_h();
    for (uint32_t i = 0, prev = sdk_node_none; i < entries; i++) {
        prev = form_entry_next(node, cell->serial, prev, true);
        SdkNode child = sdk_child(node, prev);
        uint32_t row_h = form_entry_row_height(child, cell->width, metrics);
        if (cell->box != 0) {
            sdk_set_state(child, (sdk_state(child) & (form_serial_mask | form_entry_main_bit)) | ((uint32_t)metrics->time_column << form_entry_time_shift));
            sdk_place(child, sdk_point(sdk_left(cell->point), top), sdk_size(cell->width, row_h));
            sdk_rect(sdk_point(sdk_left(cell->point), top + row_h), sdk_size(cell->width, thick), sdk_box_divider);
        }
        top += row_h + thick;
    }
    return top;
}

static uint32_t day_list_step(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics, bool draw) {
    uint32_t entries = form_entry_day_count(node, cell->serial);
    if (entries == 0 && cell->serial != metrics->chosen) { return sdk_top(cell->point); }
    uint32_t top = sdk_top(cell->point), thick = div_h(), h_h = head_h(metrics), inner = inner_of(cell->width, metrics->gap);
    if (draw) {
        sdk_rect(cell->point, sdk_size(cell->width, thick), sdk_box_divider);
        scratch_heading(cell->serial);
        SdkPoint head_at = sdk_point(sdk_left(cell->point) + metrics->gap, top + thick + form_centered(h_h, metrics->line_body));
        sdk_text_draw_width(node, sdk_ref_scratch, head_at, sdk_style_strong | sdk_text_one_line | inner << sdk_text_width_shift);
        sdk_rect(sdk_point(sdk_left(cell->point), top + thick + h_h), sdk_size(cell->width, thick), sdk_box_divider);
    }
    FormDayCell next = {sdk_point(sdk_left(cell->point), top + thick * form_halves + h_h), cell->serial, draw ? 1u : 0u, cell->width};
    return entries == 0 ? day_empty_step(node, &next, metrics, draw) : day_rows_step(node, &next, metrics, entries);
}

static uint32_t shown_month(SdkNode node, uint32_t chosen) {
    uint32_t moved = sdk_state(node) & form_serial_mask, month = form_serial_in(node, form_calendar_month);
    uint32_t fallback = chosen != 0 ? chosen : form_serial_in(node, form_calendar_today);
    if (moved != 0) { return form_month_start(moved); }
    return month != 0 && (chosen == 0 || form_month_start(chosen) != month) ? month : form_month_start(fallback != 0 ? fallback : form_serial(form_today()));
}

SdkSize form_entries_measure(SdkNode node, SdkSize max) {
    uint32_t width = form_fill(max, sdk_pack_mask), chosen = form_serial_in(node, form_calendar_value), shown = shown_month(node, chosen);
    sync_children(node, has_entries(node) && width / form_week_days >= sdk_token(sdk_token_font_size_body) * wide_columns);
    FormEntriesMetrics metrics = {0};
    fill_metrics(node, width, shown, &metrics);
    metrics.today = form_serial_in(node, form_calendar_today);
    metrics.chosen = chosen;
    uint32_t days = month_days(shown);
    metrics.time_column = short_of(metrics.entries_mode != 0 && metrics.wide == 0 ? time_column_of(node, shown, shown + days - 1, width) : 0);
    uint32_t total = metrics.title_height + week_h(&metrics) + (uint32_t)metrics.weeks * metrics.day_height;
    uint32_t from = chosen >= shown && chosen < shown + days ? chosen : shown;
    for (uint32_t serial = from; metrics.entries_mode != 0 && metrics.wide == 0 && serial < shown + days; serial++) {
        FormDayCell cell = {sdk_point(0, total), serial, 0, width};
        total = day_list_step(node, &cell, &metrics, false);
    }
    return sdk_size(metrics.entries_mode != 0 ? width : (uint32_t)metrics.column * form_week_days, total);
}

static void scratch_day_a11y(SdkNode node, uint32_t serial, uint32_t today) {
    scratch_heading(serial);
    if (serial == today) { form_entry_put_comma(); form_entry_put_slice(entry_words + off_today, len_today); }
    uint32_t first = form_entry_next(node, serial, sdk_node_none, false);
    bool has_main = first != sdk_node_none && (sdk_state(sdk_child(node, first)) & form_entry_main_bit) != 0;
    uint32_t accounted = has_main ? 1u : 0u;
    if (has_main) { form_entry_put_comma(); form_scratch_text(sdk_child(node, first), form_calendar_entry_text); }
    accounted += form_entry_append_alerts(node, serial, sdk_tone_error) + form_entry_append_alerts(node, serial, sdk_tone_warning);
    uint32_t total = form_entry_day_count(node, serial);
    if (total > accounted) {
        form_entry_put_comma(); form_entry_put_decimal(total - accounted); form_entry_put_slice(entry_words + off_more, len_more);
    }
}

static void paint_nav_arrows(SdkPoint point, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    for (uint32_t side = 0; side < form_halves; side++) {
        uint32_t cell_x = sdk_left(point) + side * metrics->column * (form_week_days - 1);
        if (marks->pointed == (side == 0 ? form_hit_previous : form_hit_next)) {
            sdk_rect(sdk_point(cell_x, sdk_top(point)), sdk_size(metrics->column, metrics->title_height),
                     sdk_box_button_borderless | (uint32_t)sdk_variant_hover << sdk_variant_shift);
        }
        sdk_icon(sdk_point(cell_x + form_centered(metrics->column, icon), sdk_top(point) + form_centered(metrics->title_height, icon)),
                 sdk_size(icon, icon), side == 0 ? icon_prev : icon_next, sdk_style_caption);
    }
}

static void paint_title(SdkNode node, SdkPoint point, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t width = (uint32_t)metrics->column * form_week_days;
    FormDate date = form_date_of(marks->shown);
    sdk_scratch_clear(); put_month_full(date.month - 1); (void)sdk_scratch_put(' '); form_entry_put_decimal(date.year);
    SdkSize text = sdk_text_size(node, sdk_ref_scratch, sdk_style_strong, 0);
    if (sdk_width(text) + (uint32_t)metrics->column * form_halves > width) {
        sdk_scratch_clear(); form_entry_put_slice(entry_words + (date.month - 1) * short_len, short_len);
        (void)sdk_scratch_put(' '); form_entry_put_decimal(date.year);
        text = sdk_text_size(node, sdk_ref_scratch, sdk_style_strong, 0);
    }
    sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(sdk_left(point) + form_centered(width, sdk_width(text)),
                        sdk_top(point) + form_centered(metrics->title_height, sdk_height(text))), sdk_style_strong | sdk_text_one_line | sdk_text_uncut);
    paint_nav_arrows(point, marks, metrics);
}

static void paint_weekdays(SdkNode node, SdkPoint point, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t top = sdk_top(point) + metrics->title_height, weekday_h = week_h(metrics), len = metrics->wide != 0 ? short_len : form_halves;
    for (uint32_t day = 0; metrics->wide == 0 && len == form_halves && day < form_week_days; day++) {
        sdk_scratch_clear();
        form_entry_put_slice(entry_words + off_week + ((day + marks->start) % form_week_days) * short_len, form_halves);
        len = sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_caption, 0)) + metrics->sign_gap > metrics->column ? 1u : form_halves;
    }
    for (uint32_t day = 0; day < form_week_days; day++) {
        sdk_scratch_clear();
        form_entry_put_slice(entry_words + off_week + ((day + marks->start) % form_week_days) * short_len, len);
        SdkSize text = sdk_text_size(node, sdk_ref_scratch, sdk_style_caption, 0);
        sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(sdk_left(point) + day * metrics->column + form_centered(metrics->column, sdk_width(text)),
                            top + form_centered(weekday_h, sdk_height(text))), sdk_style_caption | sdk_text_one_line | sdk_text_uncut);
    }
}

static void draw_cell_ring(SdkPoint cell, SdkSize size) {
    uint32_t thin = sdk_token(sdk_token_border_width);
    sdk_rect(cell, sdk_size(sdk_width(size), thin), sdk_box_button_primary);
    sdk_rect(sdk_point(sdk_left(cell), sdk_top(cell) + sdk_height(size) - thin), sdk_size(sdk_width(size), thin), sdk_box_button_primary);
    sdk_rect(cell, sdk_size(thin, sdk_height(size)), sdk_box_button_primary);
    sdk_rect(sdk_point(sdk_left(cell) + sdk_width(size) - thin, sdk_top(cell)), sdk_size(thin, sdk_height(size)), sdk_box_button_primary);
}

static uint32_t cell_box_kind(SdkSize size, uint32_t serial, const FormDayMarks *marks, bool *ringed) {
    bool chosen = marks->first != 0 && serial >= marks->first && serial <= marks->last;
    uint32_t off = sdk_box_button_borderless | (uint32_t)sdk_variant_disabled << sdk_variant_shift;
    uint32_t box = chosen ? sdk_box_button_primary : (form_allowed(marks, serial) ? sdk_box_count : off);
    *ringed = cramped(sdk_width(size)) && box == sdk_box_button_primary;
    return *ringed ? sdk_box_selection : box;
}

static uint32_t paint_cell_box(SdkPoint cell, SdkSize size, uint32_t serial, const FormDayMarks *marks) {
    bool ringed = false;
    uint32_t box = cell_box_kind(size, serial, marks, &ringed);
    if (serial == marks->pointed && form_allowed(marks, serial)) {
        sdk_rect(cell, size, (box == sdk_box_count ? sdk_box_button_borderless : box) | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    } else if (box != sdk_box_count) { sdk_rect(cell, size, box); }
    if (ringed) { draw_cell_ring(cell, size); }
    if (marks->ring && serial == marks->cursor) { sdk_rect(cell, size, sdk_box_focus_ring); }
    return box;
}

static uint32_t draw_today_pill(const FormDayCell *cell, SdkSize digits, uint32_t text_y, const FormEntriesMetrics *metrics) {
    bool inverse = cell->box == sdk_box_button_primary;
    uint32_t pill_h = sdk_height(digits), limit = metrics->column > pill_pad ? metrics->column - pill_pad : metrics->column;
    uint32_t pill_w = form_less(form_more(sdk_width(digits) + metrics->gap, pill_h), limit);
    uint32_t pill_x = sdk_left(cell->point) + (metrics->wide != 0 ? metrics->gap / form_halves : form_centered(metrics->column, pill_w));
    form_entry_bar(sdk_point(pill_x, text_y), pill_h, sdk_size(pill_w, pill_h), sdk_token(inverse ? sdk_token_color_mark_text : sdk_token_color_mark));
    return pill_x + form_centered(pill_w, sdk_width(digits));
}

static void paint_day_number(const FormDayCell *cell, int32_t day, const FormEntriesMetrics *metrics) {
    bool inverse = cell->box == sdk_box_button_primary, is_cramped = cramped(metrics->column);
    uint32_t plain = is_cramped ? sdk_style_caption : sdk_style_body, style = inverse ? sdk_style_inverse : plain;
    SdkSize digits = sdk_value_size(day, 0, style);
    uint32_t text_x = sdk_left(cell->point) + (metrics->wide != 0 ? metrics->gap : form_centered(metrics->column, sdk_width(digits)));
    uint32_t text_y = sdk_top(cell->point) + (metrics->entries_mode != 0 ? metrics->gap / form_halves : form_centered(metrics->day_height, sdk_height(digits)));
    if (cell->serial == metrics->today) {
        text_x = draw_today_pill(cell, digits, text_y, metrics);
        style = inverse ? plain : (is_cramped ? sdk_style_chosen_caption : sdk_style_chosen);
    }
    sdk_value_draw(day, 0, sdk_point(text_x, text_y), style);
}

static void draw_count_cell(SdkNode node, const FormDayCell *cell, uint32_t total, const FormEntriesMetrics *metrics) {
    bool inverse = cell->box == sdk_box_button_primary, has_main = false;
    uint32_t main_tone = sdk_tone_plain, worst = form_entry_day_worst(node, cell->serial, &main_tone, &has_main);
    sdk_scratch_clear(); form_entry_put_decimal(total);
    if (worst == sdk_tone_error || worst == sdk_tone_warning) { (void)sdk_scratch_put('!'); }
    uint32_t style = (inverse ? sdk_style_inverse : (sdk_style_caption | worst << sdk_text_tone_shift)) | sdk_text_one_line | sdk_text_uncut;
    uint32_t top = sdk_top(cell->point) + metrics->gap / form_halves + number_h(metrics->column);
    uint32_t width = sdk_width(sdk_text_size(node, sdk_ref_scratch, style, 0));
    sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(sdk_left(cell->point) + form_centered(metrics->column, width), top), style);
    if (has_main) {
        uint32_t bar_w = form_less(metrics->bar_width, metrics->column > pill_pad ? metrics->column - pill_pad : metrics->column);
        form_entry_bar(sdk_point(sdk_left(cell->point) + form_centered(metrics->column, bar_w), top + metrics->line_caption),
                       metrics->bar_height, sdk_size(bar_w, metrics->bar_height), form_entry_tone_colour(main_tone, inverse));
    }
}

static void draw_wide_cell(SdkNode node, const FormDayCell *cell, uint32_t total, const FormEntriesMetrics *metrics) {
    bool inverse = cell->box == sdk_box_button_primary;
    uint32_t show = total > max_shown ? keep_more : total, inner = inner_of(metrics->column, metrics->gap), line_step = line_h(metrics);
    uint32_t top = sdk_top(cell->point) + metrics->gap / form_halves + number_h(metrics->column) + metrics->sign_gap;
    for (uint32_t i = 0, prev = sdk_node_none; i < show; i++) {
        prev = form_entry_next(node, cell->serial, prev, false);
        SdkNode child = sdk_child(node, prev);
        sdk_set_state(child, (sdk_state(child) & (form_serial_mask | form_entry_main_bit | form_entry_wide_bit)) | (inverse ? form_entry_inverse_bit : 0));
        sdk_place(child, sdk_point(sdk_left(cell->point) + metrics->gap, top), sdk_size(inner, line_step));
        top += line_step;
    }
    if (total > show) {
        sdk_scratch_clear(); form_entry_put_decimal(total - show); form_entry_put_slice(entry_words + off_more, len_more);
        uint32_t base = inverse ? sdk_style_inverse : (sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift);
        SdkPoint text_at = sdk_point(sdk_left(cell->point) + metrics->gap, top + form_centered(line_step, metrics->line_caption));
        sdk_text_draw_width(node, sdk_ref_scratch, text_at, base | sdk_text_one_line | inner << sdk_text_width_shift);
    }
}

static void paint_sign_picks(SdkNode node, SdkPoint at_point, uint32_t packed, const FormEntriesMetrics *metrics) {
    uint32_t show = packed & pick_count_mask, left = sdk_left(at_point), top = sdk_top(at_point), sign_h = form_more(metrics->sign, metrics->line_caption);
    bool inverse = (packed & pick_inv_bit) != 0;
    for (uint32_t i = 0; i < show; i++) {
        SdkNode child = sdk_child(node, (packed >> (pick_shift + i * pick_bits)) & pick_mask);
        uint32_t flags = (inverse ? inv_bit : 0u) | ((sdk_state(child) & form_entry_main_bit) != 0 ? main_bit : dot_bit);
        form_entry_sign(child, sdk_point(left, top), sdk_size(sign_h, flags), metrics);
        left += form_entry_sign_width(child, metrics) + metrics->sign_gap;
    }
}

static void draw_sign_cell(SdkNode node, const FormDayCell *cell, uint32_t total, const FormEntriesMetrics *metrics) {
    bool inverse = cell->box == sdk_box_button_primary;
    uint32_t show = total > max_shown ? keep_more : total, packed = show | (inverse ? pick_inv_bit : 0u), row_w = 0, plus_w = 0;
    uint32_t style = (inverse ? sdk_style_inverse : (sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift)) | sdk_text_one_line | sdk_text_uncut;
    for (uint32_t i = 0, prev = sdk_node_none; i < show; i++) {
        prev = form_entry_next(node, cell->serial, prev, false);
        packed |= (prev & pick_mask) << (pick_shift + i * pick_bits);
        row_w += (i > 0 ? metrics->sign_gap : 0) + form_entry_sign_width(sdk_child(node, prev), metrics);
    }
    if (total > show) {
        sdk_scratch_clear(); (void)sdk_scratch_put('+'); form_entry_put_decimal(total - show);
        plus_w = sdk_width(sdk_text_size(node, sdk_ref_scratch, style, 0)); row_w += metrics->sign_gap + plus_w;
    }
    uint32_t left = sdk_left(cell->point) + form_centered(metrics->column, row_w), sign_h = form_more(metrics->sign, metrics->line_caption);
    uint32_t top = sdk_top(cell->point) + metrics->gap / form_halves + number_h(metrics->column) + metrics->sign_gap;
    paint_sign_picks(node, sdk_point(left, top), packed, metrics);
    SdkPoint plus_at = sdk_point(left + row_w - plus_w, top + form_centered(sign_h, metrics->line_caption));
    if (total > show) { sdk_text_draw_width(node, sdk_ref_scratch, plus_at, style); }
}

static void emit_week_a11y(SdkNode node, const FormDayCell *cell, uint32_t slot, const FormEntriesMetrics *metrics) {
    uint32_t col = slot % form_week_days, week = slot / form_week_days + 1, row = sdk_a11y_row(node, week, 0, sdk_role_row);
    if (row != sdk_node_none) {
        sdk_a11y_row_box(row, sdk_point(sdk_left(cell->point) - col * metrics->column, sdk_top(cell->point)),
                         sdk_size((uint32_t)metrics->column * form_week_days, metrics->day_height));
        sdk_a11y_row_position(row, sdk_axis_vertical, week + 1, 0);
        sdk_a11y_row_position(row, sdk_axis_horizontal, 0, form_week_days);
    }
}

static void emit_day_a11y(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t slot = leading_of(marks->shown, marks->start) + cell->serial - marks->shown;
    uint32_t col = slot % form_week_days, week = slot / form_week_days + 1;
    if (col == 0 || cell->serial == marks->shown) { emit_week_a11y(node, cell, slot, metrics); }
    uint32_t entry = sdk_a11y_row(node, week, col + 1, sdk_role_cell);
    if (entry == sdk_node_none) { return; }
    sdk_a11y_row_box(entry, cell->point, sdk_size(metrics->column, metrics->day_height));
    sdk_a11y_row_position(entry, sdk_axis_vertical, week + 1, 0);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, col + 1, form_week_days);
    scratch_day_a11y(node, cell->serial, metrics->today);
    sdk_a11y_row_text(entry, sdk_ref_scratch);
    bool chosen = marks->chosen_first != 0 && cell->serial >= marks->chosen_first && cell->serial <= marks->chosen_last;
    sdk_a11y_row_state(entry, sdk_a11y_has_selected | (chosen ? sdk_a11y_selected : 0) |
                       (form_allowed(marks, cell->serial) ? 0 : sdk_a11y_disabled) | (cell->serial == marks->cursor ? sdk_a11y_active : 0));
}

static void paint_week_dividers(SdkPoint origin, uint32_t grid_top, const FormEntriesMetrics *metrics) {
    uint32_t thick = div_h();
    for (uint32_t week = 0; metrics->entries_mode != 0 && week < metrics->weeks; week++) {
        sdk_rect(sdk_point(sdk_left(origin), grid_top + week * metrics->day_height),
                 sdk_size((uint32_t)metrics->column * form_week_days, thick), sdk_box_divider);
    }
}

static void paint_grid_days(SdkNode node, SdkPoint origin, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t first = leading_of(marks->shown, marks->start), grid_top = sdk_top(origin) + metrics->title_height + week_h(metrics);
    uint32_t days = form_less(month_days(marks->shown), max_month_days);
    paint_week_dividers(origin, grid_top, metrics);
    for (uint32_t day = 0; day < days; day++) {
        uint32_t slot = first + day, serial = marks->shown + day;
        SdkPoint where = sdk_point(sdk_left(origin) + slot % form_week_days * metrics->column, grid_top + slot / form_week_days * metrics->day_height);
        FormDayCell cell = {where, serial, paint_cell_box(where, sdk_size(metrics->column, metrics->day_height), serial, marks), metrics->column};
        paint_day_number(&cell, (int32_t)day + 1, metrics);
        uint32_t total = metrics->entries_mode != 0 ? form_entry_day_count(node, serial) : 0;
        if (total > 0 && metrics->wide != 0) { draw_wide_cell(node, &cell, total, metrics); }
        else if (total > 0 && metrics->counts != 0) { draw_count_cell(node, &cell, total, metrics); }
        else if (total > 0) { draw_sign_cell(node, &cell, total, metrics); }
        emit_day_a11y(node, &cell, marks, metrics);
    }
}

static void finish_entries_paint(SdkNode node, SdkPoint point, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t width = sdk_width(sdk_child_size(node)), days = month_days(marks->shown);
    uint32_t grid_h = metrics->title_height + week_h(metrics) + (uint32_t)metrics->weeks * metrics->day_height, top = sdk_top(point) + grid_h;
    uint32_t from = metrics->wide != 0 ? marks->shown
                    : (metrics->chosen >= marks->shown && metrics->chosen < marks->shown + days ? metrics->chosen : marks->shown);
    for (uint32_t serial = from; metrics->entries_mode != 0 && metrics->wide == 0 && serial < marks->shown + days; serial++) {
        FormDayCell cell = {sdk_point(sdk_left(point), top), serial, 0, width};
        top = day_list_step(node, &cell, metrics, true);
    }
    sdk_focus(node, point, sdk_size(width, grid_h));
    form_month_a11y(node, marks, sdk_slot_count, sdk_writes(node, form_calendar_value) != 0 ? 0 : sdk_a11y_read_only);
    if (metrics->entries_mode != 0) {
        form_entry_hide_unplaced(node, from, marks->shown + days, metrics->wide != 0);
        form_entry_emit_a11y(node, from, marks->shown + days, metrics->wide != 0);
    }
}

void form_entries_paint(SdkNode node, SdkPoint point, SdkSize size, const FormDayMarks *marks) {
    uint32_t width = sdk_width(size), days = month_days(marks->shown);
    sync_children(node, has_entries(node) && width / form_week_days >= sdk_token(sdk_token_font_size_body) * wide_columns);
    FormEntriesMetrics metrics = {0};
    fill_metrics(node, width, marks->shown, &metrics);
    metrics.today = form_serial_in(node, form_calendar_today);
    metrics.chosen = form_serial_in(node, form_calendar_value);
    bool want_time = metrics.entries_mode != 0 && metrics.wide == 0;
    metrics.time_column = short_of(want_time ? time_column_of(node, marks->shown, marks->shown + days - 1, width) : 0);
    SdkPoint origin = sdk_point(sdk_left(point) + form_centered(width, (uint32_t)metrics.column * form_week_days), sdk_top(point));
    paint_title(node, origin, marks, &metrics);
    paint_weekdays(node, origin, marks, &metrics);
    paint_grid_days(node, origin, marks, &metrics);
    finish_entries_paint(node, point, marks, &metrics);
}

uint32_t form_entries_hit(SdkNode node, const FormDayMarks *marks, SdkPoint where) {
    FormEntriesMetrics metrics = {0};
    fill_metrics(node, sdk_width(sdk_child_size(node)), marks->shown, &metrics);
    uint32_t col = form_less(sdk_left(where) / metrics.column, form_week_days - 1);
    if (sdk_top(where) < metrics.title_height) {
        return col == 0 ? form_hit_previous : (col == form_week_days - 1 ? form_hit_next : form_hit_none);
    }
    uint32_t header = metrics.title_height + week_h(&metrics), first = leading_of(marks->shown, marks->start);
    uint32_t week = sdk_top(where) >= header ? (sdk_top(where) - header) / metrics.day_height : metrics.weeks;
    uint32_t slot = week * form_week_days + col;
    return week < metrics.weeks && slot >= first && slot - first < month_days(marks->shown) ? marks->shown + slot - first : form_hit_none;
}
