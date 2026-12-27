#include "parts.h"

enum {
    when_wide_day = 28,
    when_year_digits = 4
};

typedef struct {
    uint32_t index;
    uint32_t count;
    uint32_t flags;
    bool hovered;
} WhenRow;

static const uint8_t times_label[] = "Times";

static bool heading_cramped(uint32_t column) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t room = column > gap ? column - gap : 0;
    return room < sdk_width(sdk_value_size(when_wide_day, 0, sdk_style_body));
}

static void put_month_title(uint32_t shown) {
    uint8_t text[form_date_bytes];
    FormDate date = form_date_of(shown);
    (void)form_date_format(date, text);
    sdk_scratch_clear();
    form_put_month(date.month);
    (void)sdk_scratch_put(' ');
    form_put_bytes(text, when_year_digits);
}

static void paint_weekday_a11y(SdkNode node, SdkPoint corner, const FormDayMarks *marks, uint32_t side) {
    uint32_t letters = heading_cramped(marks->column) ? 1 : form_halves;
    for (uint32_t day = 0; day < form_week_days; day++) {
        uint32_t entry = sdk_a11y_row(node, 0, day + 1, sdk_role_columnheader);
        if (entry == sdk_node_none) {
            continue;
        }
        sdk_a11y_row_box(entry, sdk_point(sdk_left(corner) + day * marks->column, sdk_top(corner) + side), sdk_size(marks->column, side));
        sdk_scratch_clear();
        form_put_weekday(day + marks->start, letters);
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    }
}

static void paint_month_heading_a11y(SdkNode node, SdkPoint corner, const FormDayMarks *marks) {
    uint32_t side = form_more(sdk_token(sdk_token_control_height), form_when_row_min);
    uint32_t title = sdk_a11y_row(node, form_when_title_row, 0, sdk_role_heading);
    if (title != sdk_node_none) {
        sdk_a11y_row_box(title, corner, sdk_size(marks->column * form_week_days, side));
        put_month_title(marks->shown);
        sdk_a11y_row_text(title, sdk_ref_scratch);
    }
    paint_weekday_a11y(node, corner, marks, side);
}

static void paint_today_mark(SdkNode node, SdkPoint corner, const FormDayMarks *marks, uint32_t chosen) {
    WhenMoment today = form_when_read(node, form_when_input_today, true);
    if (!today.valid || form_month_start(today.serial) != marks->shown) {
        return;
    }
    uint32_t slot = form_weekday(form_date_of(marks->shown)) + today.serial - marks->shown;
    uint32_t height = form_more(sdk_token(sdk_token_control_height), form_when_row_min);
    uint32_t thick = form_more(sdk_token(sdk_token_border_width) * form_halves, form_halves);
    uint32_t bar_width = marks->column / form_halves;
    uint32_t left = sdk_left(corner) + slot % form_week_days * marks->column + form_centered(marks->column, bar_width);
    uint32_t top = sdk_top(corner) + (slot / form_week_days + form_halves + 1) * height - thick * form_halves;
    sdk_rect(sdk_point(left, top), sdk_size(bar_width, thick), today.serial == chosen ? sdk_box_surface : sdk_box_button_primary);
}

static void draw_field_value(SdkNode node, SdkPoint inside, uint32_t width, WhenMoment value) {
    bool off = form_when_disabled(node);
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t taken = pad * form_halves + icon + sdk_token(sdk_token_gap);
    uint32_t limit = width > taken ? width - taken : 0;
    uint32_t style = (off ? sdk_style_placeholder : sdk_style_body) | sdk_text_one_line | limit << sdk_text_width_shift;
    if (sdk_text_length(node, form_when_input_value) == 0) {
        sdk_text_draw_width(node, form_when_input_placeholder, inside, sdk_style_placeholder | sdk_text_one_line | limit << sdk_text_width_shift);
    } else if (value.valid) {
        form_when_scratch_words(value, form_when_with_time(node));
        sdk_text_draw_width(node, sdk_ref_scratch, inside, style);
    } else {
        sdk_text_draw_width(node, form_when_input_value, inside, style);
    }
}

static void paint_field(SdkNode node, SdkPoint point, uint32_t width, WhenMoment value) {
    bool off = form_when_disabled(node);
    bool open = form_when_open(node) && !off;
    bool wrong = !value.valid && sdk_text_length(node, form_when_input_value) > 0;
    uint32_t extra = (off ? sdk_variant_disabled : 0) | (wrong ? sdk_variant_error : 0);
    SdkPoint inside = form_field_marked(node, form_when_input_label, (FormBox){point, sdk_size(width, form_when_field_height(node))}, extra);
    draw_field_value(node, inside, width, value);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t right = sdk_left(point) + width - form_less(width, icon + sdk_token(sdk_token_control_padding));
    uint32_t top = sdk_top(inside) + form_centered(sdk_token(sdk_token_line_height_body), icon);
    uint32_t icon_style = off ? sdk_style_placeholder : (open ? sdk_style_link : sdk_style_body);
    sdk_icon(sdk_point(right, top), sdk_size(icon, icon), form_icon_calendar, icon_style);
}

static void announce_closed(SdkNode node, WhenMoment value) {
    bool off = form_when_disabled(node);
    bool empty = sdk_text_length(node, form_when_input_value) == 0;
    bool wrong = !value.valid && !empty;
    uint32_t flags = sdk_a11y_has_expanded | (off ? sdk_a11y_disabled : 0) | (wrong ? sdk_a11y_invalid : 0);
    sdk_a11y(node, sdk_role_combobox, form_when_input_label);
    if (empty) {
        sdk_a11y_state(node, flags, sdk_slot_count);
        sdk_a11y_description(node, form_when_input_placeholder);
    } else if (value.valid) {
        form_when_scratch_words(value, form_when_with_time(node));
        sdk_a11y_state(node, flags, sdk_ref_scratch);
    } else {
        sdk_a11y_state(node, flags, form_when_input_value);
    }
}

static void announce_time_row(SdkNode node, SdkPoint origin, SdkSize size, const WhenRow *row) {
    uint32_t entry = sdk_a11y_row(node, form_when_time_row_base + row->index, 0, sdk_role_option);
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, origin, size);
        sdk_a11y_row_position(entry, sdk_axis_vertical, row->index + 1, row->count);
        sdk_a11y_row_text(entry, sdk_ref_scratch);
        sdk_a11y_row_state(entry, row->flags);
    }
}

static uint32_t time_row_box(const WhenRow *row) {
    if ((row->flags & sdk_a11y_selected) != 0) {
        return sdk_box_button_primary;
    }
    return row->hovered ? sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift : sdk_box_count;
}

static void paint_time_row(SdkNode node, SdkPoint origin, const WhenLayout *layout, const WhenRow *row) {
    uint32_t inset = layout->beside ? form_more(sdk_token(sdk_token_border_width), 1) : 0;
    SdkSize size = sdk_size(layout->time_width > inset ? layout->time_width - inset : layout->time_width, layout->time_row_height);
    uint32_t box = time_row_box(row);
    if (box != sdk_box_count) {
        sdk_rect(origin, size, box);
    }
    if ((row->flags & sdk_a11y_active) != 0) {
        sdk_rect(origin, size, sdk_box_focus_ring);
    }
    uint32_t style = (row->flags & sdk_a11y_disabled) != 0 ? sdk_style_placeholder
                     : ((row->flags & sdk_a11y_selected) != 0 ? sdk_style_inverse : sdk_style_body);
    SdkSize text = sdk_text_size(node, sdk_ref_scratch, style, 0);
    SdkPoint pos = sdk_point(sdk_left(origin) + form_centered(sdk_width(size), sdk_width(text)),
                             sdk_top(origin) + form_centered(sdk_height(size), sdk_height(text)));
    sdk_text_draw_width(node, sdk_ref_scratch, pos, style | sdk_text_one_line | sdk_text_uncut);
    announce_time_row(node, origin, size, row);
}

static uint32_t time_row_flags(SdkNode node, uint32_t index, uint32_t cursor_day, const WhenRule *rule) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    uint32_t minutes = form_when_time_at(index, rule->step, rule->extra);
    bool allowed = form_when_moment_allowed(cursor_day, minutes, rule);
    bool chosen = value.valid && value.has_time && value.minutes == minutes;
    bool active = (sdk_state(node) & form_when_in_times) != 0 && form_when_time_cursor(node) == index;
    return sdk_a11y_has_selected | (chosen ? sdk_a11y_selected : 0) | (allowed ? 0 : sdk_a11y_disabled) | (active ? sdk_a11y_active : 0);
}

static bool row_in_panel(uint32_t row_top, SdkPoint base, const WhenLayout *layout) {
    uint32_t min_top = sdk_top(base) + layout->panel_top;
    return !layout->scrolls || (row_top >= min_top && row_top + layout->time_row_height <= min_top + layout->panel_height);
}

static void paint_times_rows(SdkNode node, SdkPoint base, const WhenLayout *layout, const WhenRule *rule) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    uint32_t cursor_day = form_when_cursor(node, value, rule->least);
    uint32_t count = form_when_time_count(rule->step, rule->extra);
    uint32_t first = form_when_time_first(node, layout, rule, value);
    uint32_t list_left = sdk_left(base) + layout->time_left;
    uint32_t list_top = sdk_top(base) + layout->time_top - layout->scroll_offset;
    uint32_t hovered = sdk_anchor(node);
    for (uint32_t i = first; i < count && i < first + layout->time_shown; i++) {
        uint32_t row_top = list_top + (i - first) * layout->time_row_height;
        if (!row_in_panel(row_top, base, layout)) {
            continue;
        }
        uint32_t flags = time_row_flags(node, i, cursor_day, rule);
        WhenRow row = {i, count, flags, hovered == form_when_time_hit_base + i && (flags & sdk_a11y_disabled) == 0};
        form_when_scratch_time(form_when_time_at(i, rule->step, rule->extra));
        paint_time_row(node, sdk_point(list_left, row_top), layout, &row);
    }
}

static void paint_listbox(SdkNode node, SdkPoint box_at, SdkSize box_size) {
    uint32_t box = sdk_a11y_row(node, form_when_listbox_row, 0, sdk_role_listbox);
    if (box != sdk_node_none) {
        sdk_a11y_row_box(box, box_at, box_size);
        form_scratch_of(times_label, sizeof times_label - 1);
        sdk_a11y_row_text(box, sdk_ref_scratch);
    }
}

static void paint_times(SdkNode node, SdkPoint base, const WhenLayout *layout, const WhenRule *rule) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    uint32_t count = form_when_time_count(rule->step, rule->extra);
    uint32_t first = form_when_time_first(node, layout, rule, value);
    uint32_t list_top = sdk_top(base) + layout->time_top - layout->scroll_offset;
    if (layout->scrolls && list_top + layout->time_height <= sdk_top(base) + layout->panel_top) {
        return;
    }
    SdkPoint box_at = sdk_point(sdk_left(base) + layout->time_left, list_top);
    SdkSize box_size = sdk_size(layout->time_width, layout->time_height);
    paint_listbox(node, box_at, box_size);
    paint_times_rows(node, base, layout, rule);
    SdkRows rows = {first, layout->time_shown, count};
    sdk_scroll_rows(node, box_at, box_size, &rows);
}

static uint32_t update_hover(SdkNode node, const WhenLayout *layout, FormDayMarks *marks, const WhenRule *rule) {
    SdkPoint where = sdk_hover_point(node);
    if (where == sdk_hover_none) {
        return form_hit_none;
    }
    uint32_t hit = form_when_hit(node, marks, layout, form_when_adjust_point(layout, where));
    if (hit == form_when_hit_field) {
        sdk_hover_takes(node, 1);
    } else if (hit >= form_when_time_hit_base) {
        uint32_t index = hit - form_when_time_hit_base;
        bool allowed = form_when_moment_allowed(marks->cursor, form_when_time_at(index, rule->step, rule->extra), rule);
        sdk_hover_takes(node, allowed ? 1 : 0);
    } else {
        form_month_point(node, marks, hit);
    }
    return hit;
}

static void paint_divider(SdkPoint month_at, const WhenLayout *layout) {
    uint32_t thick = form_more(sdk_token(sdk_token_divider_thickness), 1);
    if (layout->beside) {
        uint32_t left = sdk_left(month_at) + layout->month_width + form_centered(sdk_token(sdk_token_gap), thick);
        sdk_rect(sdk_point(left, sdk_top(month_at)), sdk_size(thick, layout->month_height), sdk_box_divider);
        return;
    }
    uint32_t top = sdk_top(month_at) + layout->month_height + form_centered(sdk_token(sdk_token_gap), thick);
    sdk_rect(sdk_point(sdk_left(month_at) - (layout->month_left - layout->time_left), top), sdk_size(layout->time_width, thick), sdk_box_divider);
}

static void announce_field_value(SdkNode node, SdkPoint point, const WhenLayout *layout, WhenMoment value) {
    uint32_t entry = sdk_a11y_row(node, form_when_value_row, 0, sdk_role_text);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, point, sdk_size(layout->panel_width, layout->field_height));
    if (sdk_text_length(node, form_when_input_value) == 0) {
        sdk_a11y_row_text(entry, form_when_input_placeholder);
    } else if (value.valid) {
        form_when_scratch_words(value, form_when_with_time(node));
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    } else {
        sdk_a11y_row_text(entry, form_when_input_value);
    }
}

static void paint_panel_month(SdkNode node, SdkPoint month_at, const FormDayMarks *marks, uint32_t chosen) {
    form_month_paint(node, month_at, marks);
    paint_today_mark(node, month_at, marks, chosen);
    paint_month_heading_a11y(node, month_at, marks);
}

static void announce_panel(SdkNode node, SdkPoint point, const WhenLayout *layout, const FormDayMarks *marks) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    if (!layout->sheet) {
        announce_field_value(node, point, layout, value);
    }
    bool wrong = !value.valid && sdk_text_length(node, form_when_input_value) > 0;
    form_month_a11y(node, marks, form_when_input_label, sdk_a11y_has_expanded | sdk_a11y_expanded | (wrong ? sdk_a11y_invalid : 0));
}

static void paint_panel_body(SdkNode node, SdkPoint point, const WhenLayout *layout, const WhenRule *rule) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    FormDayMarks marks;
    form_when_marks_for(node, value, rule, &marks);
    marks.column = form_calendar_column(layout->month_width);
    SdkPoint month_at = sdk_point(sdk_left(point) + layout->month_left, sdk_top(point) + layout->month_top - layout->scroll_offset);
    if (!layout->scrolls || layout->scroll_offset == 0) {
        paint_panel_month(node, month_at, &marks, value.valid ? value.serial : 0);
        if (layout->has_time) {
            paint_divider(month_at, layout);
        }
    }
    if (layout->has_time) {
        paint_times(node, point, layout, rule);
    }
    announce_panel(node, point, layout, &marks);
}

static void paint_panel(SdkNode node, SdkPoint point, const WhenLayout *layout, WhenMoment value) {
    WhenRule rule = form_when_rule(node, value);
    FormDayMarks marks;
    form_when_marks_for(node, value, &rule, &marks);
    marks.column = form_calendar_column(layout->month_width);
    sdk_set_anchor(node, update_hover(node, layout, &marks, &rule));
    SdkPoint panel_at = sdk_point(sdk_left(point) + layout->panel_left, sdk_top(point) + layout->panel_top);
    SdkSize panel_size = sdk_size(layout->panel_width, layout->panel_height);
    sdk_rect(panel_at, panel_size, sdk_box_card);
    if (layout->sheet) {
        sdk_overlay_box(node, panel_at, panel_size, sdk_box_card);
    }
    paint_panel_body(node, point, layout, &rule);
}

static void paint_open(SdkNode node, SdkPoint point, SdkSize size, WhenMoment value) {
    form_when_sync(node, value);
    WhenLayout layout;
    form_when_layout(node, size, (sdk_state(node) & form_when_sheet_bit) != 0, &layout);
    if (!layout.sheet) {
        paint_field(node, point, sdk_width(size), value);
    }
    paint_panel(node, point, &layout, value);
    SdkPoint target = layout.sheet ? sdk_point(sdk_left(point) + layout.panel_left, sdk_top(point) + layout.panel_top) : point;
    SdkSize box = layout.sheet ? sdk_size(layout.panel_width, layout.panel_height) : size;
    sdk_focus(node, target, box);
}

void form_when_paint(SdkNode node, SdkPoint point, SdkSize size) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    if (form_when_open(node) && !form_when_disabled(node)) {
        paint_open(node, point, size, value);
        return;
    }
    paint_field(node, point, sdk_width(size), value);
    if (!form_when_disabled(node)) {
        sdk_focus(node, point, size);
    }
    announce_closed(node, value);
}
