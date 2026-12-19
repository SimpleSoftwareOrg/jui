#include "parts.h"

enum {
    calendar_least = 36,
    range_bytes = 24,
    months = 12,
    day_mask = 0xFF,
    day_held = 0x100,
    month_title_bytes = 7
};

static uint32_t calendar_cell(void) {
    uint32_t control = sdk_token(sdk_token_control_height);
    return control > calendar_least ? control : calendar_least;
}

SdkSize form_range_measure(SdkNode node, SdkSize max) {
    return form_field_measure(node, form_date_range_picker_label, max);
}

static uint32_t range_text(SdkNode node, uint8_t *text) {
    uint32_t used = form_read_text(node, form_date_range_picker_start, text, form_date_bytes);
    if (used == 0) {
        return 0;
    }
    text[used] = ' ';
    text[used + 1] = '-';
    text[used + form_halves] = ' ';
    used += form_halves + 1;
    return used + form_read_text(node, form_date_range_picker_end, text + used, form_date_bytes);
}

void form_range_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint8_t text[range_bytes];
    SdkPoint inside = form_field_box(node, form_date_range_picker_label, point, size);
    uint32_t used = range_text(node, text);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t right = sdk_left(point) + sdk_width(size) - form_less(sdk_width(size), icon + sdk_token(sdk_token_control_padding));
    form_draw_bytes(node, text, used, inside);
    sdk_icon(sdk_point(right, sdk_top(inside) + form_centered(sdk_token(sdk_token_line_height_body), icon)), sdk_size(icon, icon), form_icon_calendar,
             sdk_style_body);
    sdk_a11y(node, sdk_role_button, form_date_range_picker_label);
}

uint32_t form_range_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (!form_activates(kind, argument)) {
        return form_held(kind);
    }
    sdk_write_flag(node, form_date_range_picker_open, sdk_number(node, form_date_range_picker_open) != 0 ? 0 : 1);
    return 1;
}

static FormDate shown_month(SdkNode node) {
    uint8_t text[form_date_bytes];
    FormDate date = form_today();
    if (form_read_text(node, form_calendar_value, text, form_date_bytes) == form_date_bytes) {
        (void)form_date_parse(text, form_date_bytes, &date);
    }
    date.day = 1;
    return date;
}

static uint32_t cursor(SdkNode node, FormDate month) {
    uint32_t chosen = sdk_state(node) & day_mask;
    return chosen >= 1 && chosen <= form_days_in_month(month.year, month.month) ? chosen : 1;
}

SdkSize form_calendar_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return sdk_size(calendar_cell() * form_week_days, calendar_cell() * (form_month_rows + 1));
}

static void paint_day(uint32_t day, SdkPoint cell, bool current) {
    if (current) {
        sdk_rect(cell, sdk_size(calendar_cell(), calendar_cell()), sdk_box_button_primary);
    }
    uint32_t style = current ? sdk_style_inverse : sdk_style_body;
    SdkSize digits = sdk_value_size((int32_t)day, 0, style);
    uint32_t left = sdk_left(cell) + form_centered(calendar_cell(), sdk_width(digits));
    SdkPoint text = sdk_point(left, sdk_top(cell) + form_centered(calendar_cell(), sdk_height(digits)));
    sdk_value_draw((int32_t)day, 0, text, style);
}

static void paint_title(SdkNode node, FormDate month, SdkPoint point) {
    uint8_t text[form_date_bytes];
    (void)form_date_format(month, text);
    sdk_scratch_clear();
    for (uint32_t i = 0; i < month_title_bytes; i++) {
        (void)sdk_scratch_put(text[i]);
    }
    uint32_t top = sdk_top(point) + form_centered(calendar_cell(), sdk_token(sdk_token_line_height_body));
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(sdk_left(point) + sdk_token(sdk_token_control_padding), top), sdk_style_strong);
}

void form_calendar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    FormDate month = shown_month(node);
    uint32_t first = form_weekday(month);
    uint32_t days = form_days_in_month(month.year, month.month);
    uint32_t chosen = cursor(node, month);
    sdk_rect(point, size, sdk_box_card);
    paint_title(node, month, point);
    for (uint32_t day = 1; day <= days; day++) {
        uint32_t slot = first + day - 1;
        SdkPoint cell = sdk_point(sdk_left(point) + slot % form_week_days * calendar_cell(), sdk_top(point) + (slot / form_week_days + 1) * calendar_cell());
        paint_day(day, cell, day == chosen && sdk_focused(node) != 0);
    }
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

static uint32_t moved(uint32_t day, uint32_t key, uint32_t days) {
    switch (key) {
    case sdk_key_left: return day > 1 ? day - 1 : day;
    case sdk_key_right: return day < days ? day + 1 : day;
    case sdk_key_home: return 1;
    case sdk_key_end: return days;
    default: return 0;
    }
}

static void commit(SdkNode node, FormDate month, uint32_t day) {
    uint8_t text[form_date_bytes];
    month.day = day;
    sdk_set_state(node, day);
    form_write_text(node, form_calendar_value, text, form_date_format(month, text));
    sdk_action(node, form_calendar_action);
}

static uint32_t day_at(FormDate month, SdkPoint where) {
    uint32_t row = sdk_top(where) / calendar_cell();
    uint32_t column = sdk_left(where) / calendar_cell();
    uint32_t slot = (row > 0 ? row - 1 : form_month_rows) * form_week_days + form_less(column, form_week_days - 1);
    uint32_t first = form_weekday(month);
    uint32_t day = slot >= first ? slot - first + 1 : 0;
    return row > 0 && day <= form_days_in_month(month.year, month.month) ? day : 0;
}

static uint32_t pressed_on(SdkNode node, FormDate month, SdkPoint where) {
    uint32_t pressed = day_at(month, where);
    if (pressed > 0) {
        sdk_set_state(node, pressed | day_held);
    }
    return 1;
}

static uint32_t released_on(SdkNode node, FormDate month, uint32_t inside) {
    uint32_t held = sdk_state(node) & day_held;
    sdk_set_state(node, sdk_state(node) & day_mask);
    if (held != 0 && inside != 0) {
        commit(node, month, cursor(node, month));
    }
    return 1;
}

uint32_t form_calendar_event(SdkNode node, uint32_t kind, uint32_t argument) {
    FormDate month = shown_month(node);
    uint32_t day = cursor(node, month);
    if (kind == sdk_event_press) {
        return pressed_on(node, month, argument);
    }
    if (kind == sdk_event_release) {
        return released_on(node, month, argument);
    }
    if (form_activates(kind, argument)) {
        commit(node, month, day);
        return 1;
    }
    uint32_t next = kind == sdk_event_key ? moved(day, argument, form_days_in_month(month.year, month.month)) : 0;
    if (next == 0) {
        return 0;
    }
    sdk_set_state(node, next);
    return 1;
}
