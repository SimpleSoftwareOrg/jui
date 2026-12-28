#include "parts.h"

enum {
    wide_columns = 8, max_shown = 3, short_len = 3, min_base = 36, quarters = 4, pill_pad = 2,
    box_touch = 44, box_pad = 8, box_gap = 4, box_edge = 2,
    box_entry = 1, box_tone_shift = 1, tone_mask = 7, day_mask = 0xFFFF, day_shift = 16, box_past = 16, box_closed = 32, box_caption = 64
};

static uint16_t short_of(uint32_t value) { return form_less(value, UINT16_MAX) & UINT16_MAX; }
static uint8_t byte_of(uint32_t value) { return form_less(value, UINT8_MAX) & UINT8_MAX; }
static uint32_t week_h(const FormEntriesMetrics *metrics) {
    return form_more((uint32_t)metrics->line_caption + metrics->gap, min_base / form_halves + metrics->gap);
}
static uint32_t div_h(void) { return form_divider_thick(); }

static bool single_month(SdkNode node) {
    return sdk_number(node, form_calendar_view) != form_calendar_view_week && sdk_number(node, form_calendar_mode) != form_calendar_mode_range;
}

static bool has_entries(SdkNode node) {
    return single_month(node) && (sdk_child_count(node) > 0 || sdk_text_length(node, form_calendar_empty_text) > 0);
}

bool form_entries_active(SdkNode node) {
    return has_entries(node) || (single_month(node) && form_serial_in(node, form_calendar_today) != 0);
}

uint32_t form_entries_column(SdkNode node, uint32_t width) {
    return has_entries(node) ? form_more(width / form_week_days, 1) : form_calendar_column(width);
}

uint32_t form_entries_inset(SdkNode node) {
    uint32_t width = sdk_width(sdk_child_size(node));
    return form_centered(width, form_entries_column(node, width) * form_week_days);
}

static uint32_t leading_of(uint32_t shown, uint32_t start) { return (form_weekday(form_date_of(shown)) + form_week_days - start) % form_week_days; }
static uint32_t month_days(uint32_t serial) {
    FormDate date = form_date_of(serial);
    return form_days_in_month(date.year, date.month);
}

static uint32_t time_column_of(SdkNode node, uint32_t shown, uint32_t end, uint32_t width) {
    uint32_t widest = 0;
    uint32_t style = sdk_style_caption | sdk_tone_quiet << sdk_text_tone_shift;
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
    uint32_t days = month_days(shown);
    uint32_t total = leading_of(shown, metrics->start) + days + form_week_days - 1;
    uint32_t num_h = form_entries_number(metrics->column);
    uint32_t top = metrics->gap / form_halves;
    uint32_t wanted = metrics->title_height;
    if (metrics->boxes != 0) {
        wanted = form_more(form_less(sdk_token(sdk_token_control_height), box_touch), num_h + box_pad) + box_gap;
    } else if (metrics->entries_mode != 0) {
        wanted = metrics->wide != 0 ? top * form_halves + num_h + metrics->sign_gap + form_entries_line(metrics) * max_shown
                 : (metrics->counts != 0 ? top + num_h + metrics->line_caption + metrics->bar_height + metrics->sign_gap * form_halves
                    : top * form_halves + num_h + metrics->sign_gap + form_more(metrics->sign, metrics->line_caption));
    }
    metrics->weeks = byte_of(metrics->entries_mode != 0 ? total / form_week_days : form_month_rows);
    metrics->day_height = short_of(metrics->boxes != 0 ? wanted : form_more(wanted, metrics->title_height));
}

__attribute__((minsize)) static void fill_metrics(SdkNode node, uint32_t width, uint32_t shown, FormEntriesMetrics *metrics) {
    form_entry_metrics(metrics);
    metrics->entries_mode = has_entries(node) ? 1 : 0;
    metrics->wide = metrics->entries_mode != 0 && width / form_week_days >= (uint32_t)metrics->body * wide_columns ? 1 : 0;
    metrics->boxes = metrics->entries_mode != 0 && metrics->wide == 0 && sdk_number(node, form_calendar_days) == form_calendar_days_boxes ? 1 : 0;
    metrics->column = short_of(form_entries_column(node, width));
    metrics->counts = metrics->entries_mode != 0 && metrics->wide == 0 &&
                      metrics->bar_width + ((uint32_t)metrics->sign + metrics->sign_gap) * form_halves > metrics->column ? 1 : 0;
    metrics->title_height = short_of(form_more(sdk_token(sdk_token_control_height), min_base));
    metrics->start = byte_of(form_week_start(node, form_calendar_first_day_of_week));
    fill_grid_heights(shown, metrics);
}

static uint32_t day_empty_step(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics, bool draw) {
    uint32_t inner = form_entries_inner(cell->width, metrics->gap);
    uint32_t slot = sdk_text_length(node, form_calendar_empty_text) > 0 ? form_calendar_empty_text : sdk_ref_scratch;
    if (slot == sdk_ref_scratch) {
        sdk_scratch_clear();
        form_entry_put_nothing();
    }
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

static uint32_t day_heading_step(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics, bool draw) {
    uint32_t top = sdk_top(cell->point) + div_h();
    uint32_t inner = form_entries_inner(cell->width, metrics->gap);
    form_entry_heading(cell->serial);
    uint32_t height = form_text_lines(node, sdk_ref_scratch, sdk_style_strong, inner) + metrics->gap;
    if (draw) {
        sdk_rect(cell->point, sdk_size(cell->width, div_h()), sdk_box_divider);
        SdkPoint where = sdk_point(sdk_left(cell->point) + metrics->gap, top + metrics->gap / form_halves);
        sdk_text_draw_width(node, sdk_ref_scratch, where, sdk_style_strong | inner << sdk_text_width_shift);
        sdk_rect(sdk_point(sdk_left(cell->point), top + height), sdk_size(cell->width, div_h()), sdk_box_divider);
    }
    return top + height + div_h();
}

static uint32_t day_list_step(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics, bool draw) {
    uint32_t entries = form_entry_day_count(node, cell->serial);
    if (metrics->boxes == 0 && entries == 0 && cell->serial != metrics->chosen) {
        return sdk_top(cell->point);
    }
    FormDayCell next = *cell;
    next.point = sdk_point(sdk_left(cell->point), day_heading_step(node, cell, metrics, draw));
    next.box = draw ? 1 : 0;
    return entries == 0 ? day_empty_step(node, &next, metrics, draw) : day_rows_step(node, &next, metrics, entries);
}

static uint32_t shown_month(SdkNode node, uint32_t chosen) {
    uint32_t moved = sdk_state(node) & form_serial_mask;
    uint32_t month = form_serial_in(node, form_calendar_month);
    uint32_t fallback = chosen != 0 ? chosen : form_serial_in(node, form_calendar_today);
    if (moved != 0) {
        return form_month_start(moved);
    }
    return month != 0 && (chosen == 0 || form_month_start(chosen) != month) ? month : form_month_start(fallback != 0 ? fallback : form_serial(form_today()));
}

__attribute__((minsize)) static void prepare_metrics(SdkNode node, uint32_t width, uint32_t shown, FormEntriesMetrics *metrics) {
    uint32_t days = month_days(shown);
    *metrics = (FormEntriesMetrics){0};
    fill_metrics(node, width, shown, metrics);
    metrics->today = form_serial_in(node, form_calendar_today);
    metrics->chosen = form_serial_in(node, form_calendar_value);
    uint32_t first = form_entry_sync(node, shown, days, metrics->wide != 0);
    metrics->day = metrics->chosen - shown < days ? metrics->chosen : metrics->today - shown < days ? metrics->today : first;
    bool want_time = metrics->entries_mode != 0 && metrics->wide == 0;
    metrics->time_column = short_of(want_time ? time_column_of(node, shown, shown + days - 1, width) : 0);
}

__attribute__((minsize)) static uint32_t walk_day_list(SdkNode node, const FormDayCell *start, const FormEntriesMetrics *metrics) {
    uint32_t days = month_days(start->serial), top = sdk_top(start->point);
    uint32_t from = metrics->chosen >= start->serial && metrics->chosen < start->serial + days ? metrics->chosen : start->serial;
    uint32_t end = start->serial + days;
    bool draw = start->box != 0;
    if (metrics->boxes != 0) {
        from = metrics->day;
        end = from + 1;
        if (from == 0) {
            top = day_empty_step(node, start, metrics, draw);
            from = UINT32_MAX;
        }
    }
    for (uint32_t serial = from; metrics->entries_mode != 0 && metrics->wide == 0 && serial < end; serial++) {
        FormDayCell cell = {sdk_point(sdk_left(start->point), top), serial, 0, start->width};
        top = day_list_step(node, &cell, metrics, draw);
    }
    return draw ? from : top;
}

SdkSize form_entries_measure(SdkNode node, SdkSize max) {
    uint32_t width = form_fill(max, sdk_pack_mask);
    uint32_t shown = shown_month(node, form_serial_in(node, form_calendar_value));
    FormEntriesMetrics metrics;
    prepare_metrics(node, width, shown, &metrics);
    uint32_t grid_h = metrics.title_height + week_h(&metrics) + (uint32_t)metrics.weeks * metrics.day_height;
    FormDayCell start = {sdk_point(0, grid_h), shown, 0, width};
    uint32_t total = walk_day_list(node, &start, &metrics);
    return sdk_size(metrics.entries_mode != 0 ? width : (uint32_t)metrics.column * form_week_days, total);
}

static uint32_t put_main(SdkNode node, uint32_t serial) {
    uint32_t first = form_entry_next(node, serial, sdk_node_none, false);
    if (first == sdk_node_none || (sdk_state(sdk_child(node, first)) & form_entry_main_bit) == 0) {
        return 0;
    }
    form_entry_put_comma();
    form_scratch_text(sdk_child(node, first), form_calendar_entry_text);
    form_entry_put_trouble(sdk_child(node, first));
    return 1;
}

static void scratch_day_a11y(SdkNode node, uint32_t serial, uint32_t today) {
    form_entry_heading(serial);
    if (serial == today) {
        form_entry_put_comma();
        form_entry_put_today();
    }
    uint32_t accounted = put_main(node, serial);
    accounted += form_entry_append_alerts(node, serial, sdk_tone_error) + form_entry_append_alerts(node, serial, sdk_tone_warning);
    uint32_t total = form_entry_day_count(node, serial);
    if (total > accounted) {
        form_entry_put_comma();
        form_entry_put_more(total - accounted);
    }
}

static void paint_title(SdkNode node, SdkPoint point, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t width = (uint32_t)metrics->column * form_week_days;
    SdkSize arrow = sdk_size(metrics->column, metrics->title_height);
    FormDate date = form_date_of(marks->shown);
    sdk_scratch_clear();
    form_entry_put_month(date.month - 1);
    (void)sdk_scratch_put(' ');
    form_entry_put_decimal(date.year);
    if (sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_strong, 0)) + (uint32_t)metrics->column * form_halves > width) {
        form_month_title(marks->shown);
    }
    form_centered_scratch(node, point, sdk_size(width, metrics->title_height), sdk_style_strong);
    form_paint_turn(point, arrow, form_hit_previous, marks->pointed);
    form_paint_turn(sdk_point(sdk_left(point) + (uint32_t)metrics->column * (form_week_days - 1), sdk_top(point)), arrow, form_hit_next, marks->pointed);
}

static void paint_weekdays(SdkNode node, SdkPoint point, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t top = sdk_top(point) + metrics->title_height, weekday_h = week_h(metrics), len = metrics->wide != 0 ? short_len : form_halves;
    SdkSize box = sdk_size(metrics->column, weekday_h);
    for (uint32_t day = 0; metrics->wide == 0 && len == form_halves && day < form_week_days; day++) {
        sdk_scratch_clear();
        form_put_weekday(day + marks->start, form_halves);
        len = sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_caption, 0)) + metrics->sign_gap > metrics->column ? 1u : form_halves;
    }
    for (uint32_t day = 0; day < form_week_days; day++) {
        sdk_scratch_clear();
        form_put_weekday(day + marks->start, len);
        form_centered_scratch(node, sdk_point(sdk_left(point) + day * metrics->column, top), box, sdk_style_caption);
    }
}

static uint32_t closed_box(void) { return sdk_box_button_borderless | (uint32_t)sdk_variant_disabled << sdk_variant_shift; }

static uint32_t cell_box_kind(uint32_t serial, const FormDayMarks *marks) {
    if (marks->first != 0 && serial >= marks->first && serial <= marks->last) {
        return sdk_box_button_primary;
    }
    return form_allowed(marks, serial) ? sdk_box_count : closed_box();
}

static void paint_ground(const FormDayCell *cell, SdkSize size, uint32_t box, bool pointed) {
    if (pointed) {
        sdk_rect(cell->point, size, (box == sdk_box_count ? sdk_box_button_borderless : box) | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    } else if (box != sdk_box_count) {
        sdk_rect(cell->point, size, box);
    }
}

static void paint_ring(const FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    if (marks->ring && cell->serial == marks->cursor) {
        sdk_rect(cell->point, sdk_size(metrics->column, metrics->day_height), sdk_box_focus_ring);
    }
}

static uint32_t paint_cell_box(const FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    SdkSize size = sdk_size(metrics->column, metrics->day_height);
    uint32_t box = cell_box_kind(cell->serial, marks);
    bool ringed = box == sdk_box_button_primary && (metrics->entries_mode != 0 || form_entries_cramped(metrics->column));
    box = ringed ? sdk_box_selection : box;
    paint_ground(cell, size, box, cell->serial == marks->pointed && form_allowed(marks, cell->serial));
    if (ringed) {
        form_paint_outline(cell->point, size, sdk_box_button_primary);
    }
    paint_ring(cell, marks, metrics);
    return box;
}

static uint32_t draw_today_pill(const FormDayCell *cell, SdkSize digits, uint32_t text_y, const FormEntriesMetrics *metrics) {
    bool inverse = cell->box == sdk_box_button_primary;
    uint32_t pill_h = sdk_height(digits);
    uint32_t limit = metrics->column > pill_pad ? metrics->column - pill_pad : metrics->column;
    uint32_t pill_w = form_less(form_more(sdk_width(digits) + metrics->gap, pill_h), limit);
    uint32_t pill_x = sdk_left(cell->point) + (metrics->wide != 0 ? metrics->gap / form_halves : form_centered(metrics->column, pill_w));
    form_entry_bar(sdk_point(pill_x, text_y), pill_h, sdk_size(pill_w, pill_h), sdk_token(inverse ? sdk_token_color_mark_text : sdk_token_color_mark));
    return pill_x + form_centered(pill_w, sdk_width(digits));
}

static uint32_t day_number_style(const FormDayCell *cell, const FormEntriesMetrics *metrics, uint32_t flags, bool caption) {
    if (cell->box == sdk_box_button_primary) { return sdk_style_inverse; }
    if (cell->box == closed_box()) {
        return flags == 0 && cell->serial == metrics->today ? (caption ? sdk_style_chosen_caption : sdk_style_chosen) : sdk_style_placeholder;
    }
    uint32_t tone = (flags >> box_tone_shift) & tone_mask;
    if (cell->box == sdk_box_day) {
        uint32_t strong = caption ? sdk_style_caption | sdk_text_strong : sdk_style_strong;
        return tone != 0 ? strong | tone << sdk_text_tone_shift : strong;
    }
    uint32_t plain = caption ? sdk_style_caption : sdk_style_body;
    if (tone != 0) { return plain | tone << sdk_text_tone_shift; }
    return cell->serial == metrics->today ? (caption ? sdk_style_chosen_caption : sdk_style_chosen) : plain;
}

__attribute__((minsize)) static void paint_day_number(SdkNode node, const FormDayCell *cell, int32_t day_flags, const FormEntriesMetrics *metrics) {
    int32_t day = day_flags & day_mask;
    uint32_t flags = (uint32_t)day_flags >> day_shift;
    bool caption = (flags & box_caption) != 0;
    flags &= ~(uint32_t)box_caption;
    uint32_t style = day_number_style(cell, metrics, flags, caption);
    sdk_scratch_clear();
    form_entry_put_decimal((uint32_t)day);
    SdkSize digits = sdk_text_size(node, sdk_ref_scratch, style, 0);
    uint32_t text_x = sdk_left(cell->point) + (metrics->wide != 0 ? metrics->gap : form_centered(metrics->column, sdk_width(digits)));
    uint32_t room = metrics->boxes != 0 ? metrics->day_height - box_gap : metrics->day_height;
    uint32_t text_y = sdk_top(cell->point) + (metrics->entries_mode != 0 && metrics->boxes == 0 ? metrics->gap / form_halves
                                                                                                : form_centered(room, sdk_height(digits)));
    if (cell->serial == metrics->today && flags == 0) {
        text_x = draw_today_pill(cell, digits, text_y, metrics);
        if (cell->box == sdk_box_button_primary) {
            style = form_entries_cramped(metrics->column) ? sdk_style_caption : sdk_style_body;
        }
    }
    sdk_text_draw_width(node, sdk_ref_scratch, sdk_point(text_x, text_y), style | sdk_text_one_line | sdk_text_uncut);
}

static uint32_t box_flags(SdkNode node, const FormDayCell *cell, const FormEntriesMetrics *metrics) {
    uint32_t worst = form_entry_day_worst(node, cell->serial, 0, 0);
    return worst == sdk_tone_plain ? 0 : box_entry | (worst >= sdk_tone_warning && cell->serial >= metrics->today ? worst << box_tone_shift : 0);
}

typedef struct {
    SdkPoint point;
    SdkSize size;
} FormBoxPlace;

static uint32_t box_width(const FormEntriesMetrics *metrics) {
    uint32_t side = metrics->day_height - box_gap;
    uint32_t across = metrics->column > box_gap ? metrics->column - box_gap : metrics->column;
    return form_less(side, across);
}

static FormBoxPlace box_place(const FormDayCell *cell, const FormEntriesMetrics *metrics) {
    uint32_t side = metrics->day_height - box_gap;
    SdkPoint point = sdk_point(sdk_left(cell->point) + form_centered(metrics->column, cell->width), sdk_top(cell->point));
    return (FormBoxPlace){point, sdk_size(cell->width, side)};
}

static bool number_fits(SdkNode node, uint32_t day, uint32_t style, uint32_t width) {
    sdk_scratch_clear(); form_entry_put_decimal(day);
    uint32_t digits = sdk_width(sdk_text_size(node, sdk_ref_scratch, style, 0));
    uint32_t edge = (sdk_token(sdk_token_focus_width) + box_edge) * form_halves;
    return digits + edge <= width;
}

static uint32_t day_frame(uint32_t tone, bool disabled) {
    uint32_t box = tone == sdk_tone_warning ? sdk_box_day_warning : sdk_box_day;
    box |= tone == sdk_tone_error ? (uint32_t)sdk_variant_error << sdk_variant_shift : 0;
    return disabled ? box | (uint32_t)sdk_variant_disabled << sdk_variant_shift : box;
}

static void paint_chosen_box(FormDayCell *cell, const FormBoxPlace *place, uint32_t flags, bool pointed) {
    if (flags == 0) { form_paint_outline(place->point, place->size, sdk_box_button_primary); cell->box = sdk_box_count; return; }
    sdk_rect(place->point, place->size, sdk_box_button_primary | (pointed ? (uint32_t)sdk_variant_hover << sdk_variant_shift : 0));
    cell->box = sdk_box_button_primary;
    uint32_t tone = (flags >> box_tone_shift) & tone_mask;
    if (tone != 0) {
        sdk_rect(place->point, place->size, day_frame(tone, false));
    }
}

static void paint_entry_box(FormDayCell *cell, const FormBoxPlace *place, uint32_t flags, uint32_t state) {
    bool past = (state & box_past) != 0, closed = (state & box_closed) != 0;
    sdk_rect(place->point, place->size, past ? sdk_box_placeholder : day_frame((flags >> box_tone_shift) & tone_mask, closed));
    cell->box = closed ? closed_box() : (past ? sdk_box_placeholder : sdk_box_day);
}

static void paint_box_shape(FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics, uint32_t flags) {
    bool allowed = form_allowed(marks, cell->serial);
    bool pointed = allowed && cell->serial == marks->pointed;
    if (pointed && cell->serial != metrics->chosen) {
        sdk_rect(cell->point, sdk_size(metrics->column, metrics->day_height),
                 sdk_box_button_borderless | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    }
    FormBoxPlace place = box_place(cell, metrics);
    if (cell->serial == metrics->chosen) {
        paint_chosen_box(cell, &place, flags, pointed);
    } else if (flags != 0) {
        uint32_t state = (cell->serial < metrics->today ? box_past : 0) | (allowed ? 0 : box_closed);
        paint_entry_box(cell, &place, flags, state);
    } else {
        cell->box = allowed ? sdk_box_count : closed_box();
    }
}

static uint32_t day_box_marker(const FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics, uint32_t flags) {
    if (cell->serial == metrics->chosen) { return flags != 0 ? sdk_box_button_primary : sdk_box_count; }
    bool allowed = form_allowed(marks, cell->serial);
    if (flags == 0) { return allowed ? sdk_box_count : closed_box(); }
    return !allowed ? closed_box() : (cell->serial < metrics->today ? sdk_box_placeholder : sdk_box_day);
}

static void paint_boxed_day(SdkNode node, FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t flags = box_flags(node, cell, metrics);
    FormDayCell styled = *cell;
    styled.box = day_box_marker(cell, marks, metrics, flags);
    uint32_t day = cell->serial - marks->shown + 1, width = box_width(metrics);
    bool caption = false;
    if ((flags != 0 || cell->serial == metrics->chosen) && !number_fits(node, day, day_number_style(&styled, metrics, flags, false), width)) {
        caption = true;
        if (!number_fits(node, day, day_number_style(&styled, metrics, flags, true), width)) {
            width = metrics->column > box_edge ? metrics->column - box_edge : metrics->column;
        }
    }
    cell->width = width;
    paint_box_shape(cell, marks, metrics, flags);
    paint_ring(cell, marks, metrics);
    paint_day_number(node, cell, (int32_t)day | (int32_t)(flags | (caption ? box_caption : 0)) << day_shift, metrics);
}

static void emit_day_a11y(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t entry = form_day_a11y(node, cell->point, cell->serial | (uint32_t)metrics->day_height << form_height_shift, marks);
    if (entry != sdk_node_none) {
        scratch_day_a11y(node, cell->serial, metrics->today);
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    }
}

static void paint_week_dividers(SdkPoint origin, uint32_t grid_top, const FormEntriesMetrics *metrics) {
    uint32_t thick = div_h();
    for (uint32_t week = 0; metrics->entries_mode != 0 && metrics->boxes == 0 && week < metrics->weeks; week++) {
        sdk_rect(sdk_point(sdk_left(origin), grid_top + week * metrics->day_height),
                 sdk_size((uint32_t)metrics->column * form_week_days, thick), sdk_box_divider);
    }
}

static void paint_grid_day(SdkNode node, FormDayCell *cell, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    if (metrics->boxes != 0) {
        paint_boxed_day(node, cell, marks, metrics);
    } else {
        cell->box = paint_cell_box(cell, marks, metrics);
        paint_day_number(node, cell, (int32_t)(cell->serial - marks->shown + 1), metrics);
        if (metrics->entries_mode != 0) {
            form_entries_cell(node, cell, metrics);
        } else {
            form_day_mark(node, cell, marks, metrics->day_height);
        }
    }
    emit_day_a11y(node, cell, marks, metrics);
}

static void paint_grid_days(SdkNode node, SdkPoint origin, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t first = leading_of(marks->shown, marks->start);
    uint32_t grid_top = sdk_top(origin) + metrics->title_height + week_h(metrics);
    paint_week_dividers(origin, grid_top, metrics);
    for (uint32_t day = 0; day < month_days(marks->shown); day++) {
        uint32_t slot = first + day;
        SdkPoint where = sdk_point(sdk_left(origin) + slot % form_week_days * metrics->column, grid_top + slot / form_week_days * metrics->day_height);
        FormDayCell cell = {where, marks->shown + day, 0, metrics->column};
        paint_grid_day(node, &cell, marks, metrics);
    }
}

static void finish_entries_paint(SdkNode node, SdkPoint point, const FormDayMarks *marks, const FormEntriesMetrics *metrics) {
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t grid_h = metrics->title_height + week_h(metrics) + (uint32_t)metrics->weeks * metrics->day_height;
    FormDayCell start = {sdk_point(sdk_left(point), sdk_top(point) + grid_h), marks->shown, 1, width};
    uint32_t from = walk_day_list(node, &start, metrics);
    if (metrics->wide != 0) {
        from = marks->shown;
    }
    sdk_focus(node, point, sdk_size(width, grid_h));
    form_month_a11y(node, marks, sdk_slot_count, sdk_writes(node, form_calendar_value) != 0 ? 0 : sdk_a11y_read_only);
    if (metrics->entries_mode != 0) {
        uint32_t end = metrics->boxes != 0 ? from + 1 : marks->shown + month_days(marks->shown);
        form_entry_hide_unplaced(node, from, end, metrics->wide != 0);
        form_entry_emit_a11y(node, from, end, metrics->wide != 0);
    }
}

__attribute__((minsize)) void form_entries_paint(SdkNode node, SdkPoint point, SdkSize size, const FormDayMarks *marks) {
    uint32_t width = sdk_width(size);
    FormEntriesMetrics metrics;
    prepare_metrics(node, width, marks->shown, &metrics);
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
