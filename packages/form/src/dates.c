#include "parts.h"

enum {
    calendar_least = 36,
    day_mask = 0xFF,
    day_held = 0x100,
    month_title_bytes = 7
};

uint32_t form_calendar_cell(void) {
    uint32_t control = sdk_token(sdk_token_control_height);
    return control > calendar_least ? control : calendar_least;
}

SdkSize form_month_size(void) {
    return sdk_size(form_calendar_cell() * form_week_days, form_calendar_cell() * (form_month_rows + 1));
}

FormDate form_month_of(SdkNode node, uint32_t slot) {
    uint8_t text[form_date_bytes];
    FormDate date = form_today();
    if (form_read_text(node, slot, text, form_date_bytes) == form_date_bytes) {
        (void)form_date_parse(text, form_date_bytes, &date);
    }
    return date;
}

uint32_t form_day_in(SdkNode node, uint32_t slot, FormDate month) {
    uint8_t text[form_date_bytes];
    FormDate date = {0, 0, 0};
    bool read = form_read_text(node, slot, text, form_date_bytes) == form_date_bytes && form_date_parse(text, form_date_bytes, &date);
    return read && date.year == month.year && date.month == month.month ? date.day : 0;
}

static uint32_t day_box(uint32_t day, FormDayMarks marks) {
    if (day == marks.first || day == marks.last) {
        return sdk_box_button_primary;
    }
    return day > marks.first && day < marks.last && marks.first > 0 ? sdk_box_selection : sdk_box_count;
}

static void paint_day(uint32_t day, SdkPoint cell, FormDayMarks marks) {
    uint32_t side = form_calendar_cell();
    uint32_t box = day_box(day, marks);
    if (box != sdk_box_count) {
        sdk_rect(cell, sdk_size(side, side), box);
    }
    if (marks.ring && day == marks.cursor) {
        sdk_rect(cell, sdk_size(side, side), sdk_box_focus_ring);
    }
    uint32_t style = box == sdk_box_button_primary ? sdk_style_inverse : sdk_style_body;
    SdkSize digits = sdk_value_size((int32_t)day, 0, style);
    uint32_t left = sdk_left(cell) + form_centered(side, sdk_width(digits));
    SdkPoint text = sdk_point(left, sdk_top(cell) + form_centered(side, sdk_height(digits)));
    sdk_value_draw((int32_t)day, 0, text, style);
}

static void paint_title(SdkNode node, FormDate month, SdkPoint point) {
    uint8_t text[form_date_bytes];
    (void)form_date_format(month, text);
    sdk_scratch_clear();
    for (uint32_t i = 0; i < month_title_bytes; i++) {
        (void)sdk_scratch_put(text[i]);
    }
    uint32_t top = sdk_top(point) + form_centered(form_calendar_cell(), sdk_token(sdk_token_line_height_body));
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(sdk_left(point) + sdk_token(sdk_token_control_padding), top), sdk_style_strong);
}

void form_month_paint(SdkNode node, FormDate month, SdkPoint point, FormDayMarks marks) {
    uint32_t side = form_calendar_cell();
    month.day = 1;
    uint32_t first = form_weekday(month);
    paint_title(node, month, point);
    for (uint32_t day = 1; day <= form_days_in_month(month.year, month.month); day++) {
        uint32_t slot = first + day - 1;
        SdkPoint cell = sdk_point(sdk_left(point) + slot % form_week_days * side, sdk_top(point) + (slot / form_week_days + 1) * side);
        paint_day(day, cell, marks);
    }
}

static uint32_t week_moved(uint32_t day, uint32_t key, uint32_t days) {
    if (key == sdk_key_up) {
        return day > form_week_days ? day - form_week_days : day;
    }
    return day + form_week_days <= days ? day + form_week_days : day;
}

uint32_t form_day_moved(uint32_t day, uint32_t key, uint32_t days) {
    switch (key) {
    case sdk_key_left: return day > 1 ? day - 1 : day;
    case sdk_key_right: return day < days ? day + 1 : day;
    case sdk_key_up:
    case sdk_key_down: return week_moved(day, key, days);
    case sdk_key_home: return 1;
    case sdk_key_end: return days;
    default: return 0;
    }
}

uint32_t form_day_at(FormDate month, SdkPoint where) {
    uint32_t row = sdk_top(where) / form_calendar_cell();
    uint32_t column = sdk_left(where) / form_calendar_cell();
    uint32_t slot = (row > 0 ? row - 1 : form_month_rows) * form_week_days + form_less(column, form_week_days - 1);
    month.day = 1;
    uint32_t first = form_weekday(month);
    uint32_t day = slot >= first ? slot - first + 1 : 0;
    return row > 0 && day <= form_days_in_month(month.year, month.month) ? day : 0;
}

static uint32_t cursor(SdkNode node, FormDate month) {
    uint32_t moved = sdk_state(node) & day_mask;
    uint32_t chosen = form_day_in(node, form_calendar_value, month);
    uint32_t day = moved != 0 ? moved : chosen;
    return day >= 1 && day <= form_days_in_month(month.year, month.month) ? day : 1;
}

SdkSize form_calendar_measure(SdkNode node, SdkSize max) {
    (void)node;
    (void)max;
    return form_month_size();
}

void form_calendar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    FormDate month = form_month_of(node, form_calendar_value);
    uint32_t chosen = form_day_in(node, form_calendar_value, month);
    FormDayMarks marks = {chosen, chosen, cursor(node, month), sdk_focus_visible(node) != 0};
    sdk_rect(point, size, sdk_box_card);
    form_month_paint(node, month, point, marks);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

static void commit(SdkNode node, FormDate month, uint32_t day) {
    uint8_t text[form_date_bytes];
    month.day = day;
    sdk_set_state(node, day);
    form_write_text(node, form_calendar_value, text, form_date_format(month, text));
    sdk_action(node, form_calendar_action);
}

static uint32_t pressed_on(SdkNode node, FormDate month, SdkPoint where) {
    uint32_t pressed = form_day_at(month, where);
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
    FormDate month = form_month_of(node, form_calendar_value);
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
    uint32_t next = kind == sdk_event_key ? form_day_moved(day, argument, form_days_in_month(month.year, month.month)) : 0;
    if (next == 0) {
        return 0;
    }
    sdk_set_state(node, next);
    return 1;
}
