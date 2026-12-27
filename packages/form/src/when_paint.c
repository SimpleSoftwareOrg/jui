#include "parts.h"

enum {
    a11y_col_shift = 9,
    a11y_col_mask = 0xF,
    a11y_role_shift = 13,
    a11y_text_shift = 21
};

typedef struct {
    uint32_t index;
    uint32_t count;
    uint32_t flags;
    bool hovered;
} WhenRow;

static const uint8_t times_label[] = "Times";

static uint32_t row_spec(uint32_t row, uint32_t col, uint32_t role, uint32_t text) {
    return row | col << a11y_col_shift | role << a11y_role_shift | text << a11y_text_shift;
}

static uint32_t row_a11y(SdkNode node, uint32_t spec, SdkPoint point, SdkSize size) {
    uint32_t entry = sdk_a11y_row(node, spec & form_when_field_mask, spec >> a11y_col_shift & a11y_col_mask, spec >> a11y_role_shift & UINT8_MAX);
    if (entry != sdk_node_none) {
        sdk_a11y_row_box(entry, point, size);
        sdk_a11y_row_text(entry, spec >> a11y_text_shift & UINT8_MAX);
    }
    return entry;
}

static void paint_month_heading_a11y(SdkNode node, SdkPoint corner, const FormDayMarks *marks) {
    uint32_t side = form_month_row_height();
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t letters = form_month_cramped(marks->column > gap ? marks->column - gap : 0) ? 1 : form_halves;
    form_month_title(marks->shown);
    (void)row_a11y(node, row_spec(form_when_title_row, 0, sdk_role_heading, sdk_ref_scratch), corner, sdk_size(marks->column * form_week_days, side));
    for (uint32_t day = 0; day < form_week_days; day++) {
        sdk_scratch_clear();
        form_put_weekday(day + marks->start, letters);
        SdkPoint cell = sdk_point(sdk_left(corner) + day * marks->column, sdk_top(corner) + side);
        (void)row_a11y(node, row_spec(0, day + 1, sdk_role_columnheader, sdk_ref_scratch), cell, sdk_size(marks->column, side));
    }
}

static void paint_today_mark(SdkNode node, SdkPoint corner, const FormDayMarks *marks, uint32_t chosen) {
    uint32_t today = form_when_serial(form_when_read(node, form_when_input_today, true));
    if (today == 0 || form_month_start(today) != marks->shown) {
        return;
    }
    uint32_t slot = form_weekday(form_date_of(marks->shown)) + today - marks->shown;
    uint32_t height = form_month_row_height();
    uint32_t thick = form_more(sdk_token(sdk_token_border_width) * form_halves, form_halves);
    uint32_t bar_width = marks->column / form_halves;
    uint32_t left = sdk_left(corner) + slot % form_week_days * marks->column + form_centered(marks->column, bar_width);
    uint32_t top = sdk_top(corner) + (slot / form_week_days + form_halves + 1) * height - thick * form_halves;
    sdk_rect(sdk_point(left, top), sdk_size(bar_width, thick), today == chosen ? sdk_box_surface : sdk_box_button_primary);
}

static uint32_t value_slot(SdkNode node, uint32_t value, uint32_t empty_slot) {
    if (sdk_text_length(node, form_when_input_value) == 0) {
        return empty_slot;
    }
    if (value == 0) {
        return form_when_input_value;
    }
    form_when_scratch_words(value, form_when_with_time(node));
    return sdk_ref_scratch;
}

static void draw_field_value(SdkNode node, SdkPoint inside, uint32_t width, uint32_t value) {
    bool off = form_when_disabled(node);
    uint32_t pad = sdk_token(sdk_token_control_padding);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t taken = pad * form_halves + icon + sdk_token(sdk_token_gap);
    uint32_t limit = width > taken ? width - taken : 0;
    uint32_t slot = value_slot(node, value, form_when_input_placeholder);
    bool muted = off || slot == form_when_input_placeholder;
    sdk_text_draw_width(node, slot, inside, (muted ? sdk_style_placeholder : sdk_style_body) | sdk_text_one_line | limit << sdk_text_width_shift);
}

static void paint_field(SdkNode node, SdkPoint point, uint32_t width, uint32_t value) {
    bool off = form_when_disabled(node);
    bool open = form_when_open(node) && !off;
    bool wrong = value == 0 && sdk_text_length(node, form_when_input_value) > 0;
    uint32_t extra = (off ? sdk_variant_disabled : 0) | (wrong ? sdk_variant_error : 0);
    SdkPoint inside = form_field_marked(node, form_when_input_label, (FormBox){point, sdk_size(width, form_when_field_height(node))}, extra);
    draw_field_value(node, inside, width, value);
    form_calendar_icon(point, width, sdk_top(inside), off ? sdk_style_placeholder : (open ? sdk_style_link : sdk_style_body));
}

static void announce_closed(SdkNode node, uint32_t value) {
    bool off = form_when_disabled(node);
    uint32_t slot = value_slot(node, value, sdk_slot_count);
    bool wrong = value == 0 && slot != sdk_slot_count;
    uint32_t flags = sdk_a11y_has_expanded | (off ? sdk_a11y_disabled : 0) | (wrong ? sdk_a11y_invalid : 0);
    sdk_a11y(node, sdk_role_combobox, form_when_input_label);
    sdk_a11y_state(node, flags, slot);
    if (slot == sdk_slot_count) {
        sdk_a11y_description(node, form_when_input_placeholder);
    }
}

static void draw_row_text(SdkNode node, SdkPoint origin, SdkSize size, uint32_t flags) {
    uint32_t style = (flags & sdk_a11y_disabled) != 0 ? sdk_style_placeholder : ((flags & sdk_a11y_selected) != 0 ? sdk_style_inverse : sdk_style_body);
    SdkSize text = sdk_text_size(node, sdk_ref_scratch, style, 0);
    SdkPoint pos = sdk_point(sdk_left(origin) + form_centered(sdk_width(size), sdk_width(text)),
                             sdk_top(origin) + form_centered(sdk_height(size), sdk_height(text)));
    sdk_text_draw_width(node, sdk_ref_scratch, pos, style | sdk_text_one_line | sdk_text_uncut);
}

static void paint_time_row(SdkNode node, SdkPoint origin, const WhenLayout *layout, const WhenRow *row) {
    uint32_t inset = layout->beside ? form_more(sdk_token(sdk_token_border_width), 1) : 0;
    SdkSize size = sdk_size(layout->time_width > inset ? layout->time_width - inset : layout->time_width, layout->time_row_height);
    uint32_t box = (row->flags & sdk_a11y_selected) != 0 ? sdk_box_button_primary
                   : (row->hovered ? sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift : sdk_box_count);
    if (box != sdk_box_count) {
        sdk_rect(origin, size, box);
    }
    if ((row->flags & sdk_a11y_active) != 0) {
        sdk_rect(origin, size, sdk_box_focus_ring);
    }
    draw_row_text(node, origin, size, row->flags);
    uint32_t entry = row_a11y(node, row_spec(form_when_time_row_base + row->index, 0, sdk_role_option, sdk_ref_scratch), origin, size);
    if (entry != sdk_node_none) {
        sdk_a11y_row_position(entry, sdk_axis_vertical, row->index + 1, row->count);
        sdk_a11y_row_state(entry, row->flags);
    }
}

static uint32_t time_row_flags(const WhenView *view, uint32_t index, uint32_t minutes, uint32_t cursor_day) {
    bool allowed = form_when_moment_allowed(cursor_day, minutes, &view->rule);
    bool chosen = view->value != 0 && form_when_has_time(view->value) && form_when_minutes(view->value) == minutes;
    bool active = (sdk_state(view->node) & form_when_in_times) != 0 && form_when_time_cursor(view->node) == index;
    return sdk_a11y_has_selected | (chosen ? sdk_a11y_selected : 0) | (allowed ? 0 : sdk_a11y_disabled) | (active ? sdk_a11y_active : 0);
}

static bool row_in_panel(uint32_t row_top, SdkPoint base, const WhenLayout *layout) {
    uint32_t min_top = sdk_top(base) + layout->panel_top;
    return !layout->scrolls || (row_top >= min_top && row_top + layout->time_row_height <= min_top + layout->panel_height);
}

static void paint_times_rows(const WhenView *view, SdkPoint base, uint32_t first, uint32_t count) {
    const WhenLayout *layout = &view->layout;
    uint32_t cursor_day = form_when_cursor(view->node, view->value, view->rule.least);
    uint32_t list_left = sdk_left(base) + layout->time_left;
    uint32_t list_top = sdk_top(base) + layout->time_top - layout->scroll_offset;
    uint32_t hovered = sdk_anchor(view->node);
    for (uint32_t i = first; i < count && i < first + layout->time_shown; i++) {
        uint32_t row_top = list_top + (i - first) * layout->time_row_height;
        if (!row_in_panel(row_top, base, layout)) {
            continue;
        }
        uint32_t minutes = form_when_time_at(i, view->rule.step, view->rule.extra);
        uint32_t flags = time_row_flags(view, i, minutes, cursor_day);
        WhenRow row = {i, count, flags, hovered == form_when_time_hit_base + i && (flags & sdk_a11y_disabled) == 0};
        form_when_scratch_time(minutes);
        paint_time_row(view->node, sdk_point(list_left, row_top), layout, &row);
    }
}

static void paint_times(const WhenView *view, SdkPoint base) {
    const WhenLayout *layout = &view->layout;
    uint32_t count = form_when_time_count(view->rule.step, view->rule.extra);
    uint32_t first = form_when_time_first(view->node, layout, &view->rule, view->value);
    uint32_t list_top = sdk_top(base) + layout->time_top - layout->scroll_offset;
    if (layout->scrolls && list_top + layout->time_height <= sdk_top(base) + layout->panel_top) {
        return;
    }
    SdkPoint box_at = sdk_point(sdk_left(base) + layout->time_left, list_top);
    SdkSize box_size = sdk_size(layout->time_width, layout->time_height);
    form_scratch_of(times_label, sizeof times_label - 1);
    (void)row_a11y(view->node, row_spec(form_when_listbox_row, 0, sdk_role_listbox, sdk_ref_scratch), box_at, box_size);
    paint_times_rows(view, base, first, count);
    SdkRows rows = {first, layout->time_shown, count};
    sdk_scroll_rows(view->node, box_at, box_size, &rows);
}

static uint32_t update_hover(const WhenView *view, FormDayMarks *marks) {
    SdkPoint where = sdk_hover_point(view->node);
    if (where == sdk_hover_none) {
        return form_hit_none;
    }
    uint32_t hit = form_when_hit(view, marks, form_when_adjust(&view->layout, where));
    if (hit == form_when_hit_field) {
        sdk_hover_takes(view->node, 1);
    } else if (hit >= form_when_time_hit_base) {
        uint32_t index = hit - form_when_time_hit_base;
        bool allowed = form_when_moment_allowed(marks->cursor, form_when_time_at(index, view->rule.step, view->rule.extra), &view->rule);
        sdk_hover_takes(view->node, allowed ? 1 : 0);
    } else {
        form_month_point(view->node, marks, hit);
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

static void paint_panel_top(const WhenView *view, SdkPoint month_at, const FormDayMarks *marks) {
    if (!view->layout.scrolls || view->layout.scroll_offset == 0) {
        form_month_paint(view->node, month_at, marks);
        paint_today_mark(view->node, month_at, marks, form_when_serial(view->value));
        paint_month_heading_a11y(view->node, month_at, marks);
        if (view->layout.has_time) {
            paint_divider(month_at, &view->layout);
        }
    }
}

static void paint_panel_body(const WhenView *view, SdkPoint point, const FormDayMarks *marks) {
    const WhenLayout *layout = &view->layout;
    paint_panel_top(view, sdk_point(sdk_left(point) + layout->month_left, sdk_top(point) + layout->month_top - layout->scroll_offset), marks);
    if (layout->has_time) {
        paint_times(view, point);
    }
    if (!layout->sheet) {
        uint32_t text = value_slot(view->node, view->value, form_when_input_placeholder);
        (void)row_a11y(view->node, row_spec(form_when_value_row, 0, sdk_role_text, text), point, sdk_size(layout->panel_width, layout->field_height));
    }
    uint32_t wrong = view->value == 0 && sdk_text_length(view->node, form_when_input_value) > 0 ? sdk_a11y_invalid : 0;
    form_month_a11y(view->node, marks, form_when_input_label, sdk_a11y_has_expanded | sdk_a11y_expanded | wrong);
}

static void paint_panel(WhenView *view, SdkPoint point) {
    const WhenLayout *layout = &view->layout;
    form_when_rule(view->node, view->value, &view->rule);
    FormDayMarks marks;
    form_when_marks_for(view->node, view->value, &view->rule, &marks);
    marks.column = form_calendar_column(layout->month_width);
    sdk_set_anchor(view->node, update_hover(view, &marks));
    SdkPoint panel_at = sdk_point(sdk_left(point), sdk_top(point) + layout->panel_top);
    SdkSize panel_size = sdk_size(layout->panel_width, layout->panel_height);
    sdk_rect(panel_at, panel_size, sdk_box_card);
    if (layout->sheet) {
        sdk_overlay_box(view->node, panel_at, panel_size, sdk_box_card);
    }
    paint_panel_body(view, point, &marks);
}

static void paint_open(SdkNode node, SdkPoint point, SdkSize size, uint32_t value) {
    form_when_sync(node, value);
    WhenView view = {.node = node, .value = value};
    form_when_layout(node, size, (sdk_state(node) & form_when_sheet_bit) != 0, &view.layout);
    if (!view.layout.sheet) {
        paint_field(node, point, sdk_width(size), value);
    }
    paint_panel(&view, point);
    SdkPoint target = view.layout.sheet ? sdk_point(sdk_left(point), sdk_top(point) + view.layout.panel_top) : point;
    SdkSize box = view.layout.sheet ? sdk_size(view.layout.panel_width, view.layout.panel_height) : size;
    sdk_focus(node, target, box);
}

void form_when_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t value = form_when_read(node, form_when_input_value, false);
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
