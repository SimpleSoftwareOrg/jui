#include "parts.h"

enum {
    range_bytes = 24,
    cursor_mask = 0xFF,
    day_held = 0x100,
    picking_end = 0x200,
    field_held = 0x400
};

static bool opened(SdkNode node) {
    return sdk_number(node, form_date_range_picker_open) != 0;
}

static uint32_t field_height(SdkNode node) {
    return form_field_line(node, form_date_range_picker_label) + sdk_token(sdk_token_control_height);
}

static uint32_t grid_top(SdkNode node) {
    return field_height(node) + sdk_token(sdk_token_gap);
}

static FormDate shown(SdkNode node) {
    return form_month_of(node, form_date_range_picker_start);
}

SdkSize form_range_measure(SdkNode node, SdkSize max) {
    SdkSize field = form_field_measure(node, form_date_range_picker_label, max);
    if (!opened(node)) {
        return field;
    }
    SdkSize grid = form_month_size();
    return sdk_size(form_more(sdk_width(field), sdk_width(grid)), grid_top(node) + sdk_height(grid));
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

static uint32_t cursor(SdkNode node, FormDate month) {
    uint32_t day = sdk_state(node) & cursor_mask;
    day = day != 0 ? day : form_day_in(node, form_date_range_picker_start, month);
    return day >= 1 && day <= form_days_in_month(month.year, month.month) ? day : 1;
}

static void paint_grid(SdkNode node, SdkPoint point) {
    FormDate month = shown(node);
    SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + grid_top(node));
    uint32_t first = form_day_in(node, form_date_range_picker_start, month);
    uint32_t last = form_day_in(node, form_date_range_picker_end, month);
    FormDayMarks marks = {first, last, cursor(node, month), sdk_focus_visible(node) != 0};
    sdk_rect(corner, form_month_size(), sdk_box_card);
    form_month_paint(node, month, corner, marks);
}

static void paint_field(SdkNode node, SdkPoint point, SdkSize size) {
    uint8_t text[range_bytes];
    SdkSize field = sdk_size(sdk_width(size), field_height(node));
    SdkPoint inside = form_field_draw(node, form_date_range_picker_label, point, field);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t right = sdk_left(point) + sdk_width(size) - form_less(sdk_width(size), icon + sdk_token(sdk_token_control_padding));
    uint32_t style = opened(node) ? sdk_style_link : sdk_style_body;
    form_draw_bytes(node, text, range_text(node, text), inside);
    sdk_icon(sdk_point(right, sdk_top(inside) + form_centered(sdk_token(sdk_token_line_height_body), icon)), sdk_size(icon, icon), form_icon_calendar, style);
}

void form_range_paint(SdkNode node, SdkPoint point, SdkSize size) {
    paint_field(node, point, size);
    if (opened(node)) {
        paint_grid(node, point);
    }
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_button, form_date_range_picker_label);
    sdk_a11y_state(node, sdk_a11y_has_expanded | (opened(node) ? sdk_a11y_expanded : 0), sdk_slot_count);
}

static void write_day(SdkNode node, uint32_t slot, FormDate month, uint32_t day) {
    uint8_t text[form_date_bytes];
    month.day = day;
    form_write_text(node, slot, text, form_date_format(month, text));
}

static void set_open(SdkNode node, bool open) {
    sdk_set_state(node, 0);
    sdk_write_flag(node, form_date_range_picker_open, open ? 1 : 0);
}

static void pick(SdkNode node, FormDate month, uint32_t day) {
    uint32_t first = form_day_in(node, form_date_range_picker_start, month);
    if ((sdk_state(node) & picking_end) == 0 || first == 0) {
        write_day(node, form_date_range_picker_start, month, day);
        write_day(node, form_date_range_picker_end, month, day);
        sdk_set_state(node, day | picking_end);
        return;
    }
    write_day(node, form_date_range_picker_start, month, form_less(first, day));
    write_day(node, form_date_range_picker_end, month, form_more(first, day));
    set_open(node, false);
}

static uint32_t pressed(SdkNode node, SdkPoint where) {
    uint32_t top = grid_top(node);
    uint32_t keep = sdk_state(node) & (cursor_mask | picking_end);
    if (sdk_top(where) < field_height(node)) {
        sdk_set_state(node, keep | field_held);
        return 1;
    }
    uint32_t day = opened(node) && sdk_top(where) >= top ? form_day_at(shown(node), sdk_point(sdk_left(where), sdk_top(where) - top)) : 0;
    if (day > 0) {
        sdk_set_state(node, (keep & picking_end) | day | day_held);
    }
    return 1;
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t state = sdk_state(node);
    sdk_set_state(node, state & (cursor_mask | picking_end));
    if (inside == 0) {
        return 1;
    }
    if ((state & field_held) != 0) {
        set_open(node, !opened(node));
    } else if ((state & day_held) != 0) {
        pick(node, shown(node), state & cursor_mask);
    }
    return 1;
}

static uint32_t closed_key(SdkNode node, uint32_t key) {
    bool activate = key == sdk_key_enter || key == sdk_key_space;
    if (activate) {
        set_open(node, true);
    }
    return activate ? 1 : 0;
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    FormDate month = shown(node);
    if (!opened(node)) {
        return closed_key(node, key);
    }
    if (key == sdk_key_escape) {
        set_open(node, false);
        return 1;
    }
    if (key == sdk_key_enter || key == sdk_key_space) {
        pick(node, month, cursor(node, month));
        return 1;
    }
    uint32_t next = form_day_moved(cursor(node, month), key, form_days_in_month(month.year, month.month));
    if (next != 0) {
        sdk_set_state(node, (sdk_state(node) & picking_end) | next);
    }
    return next != 0 ? 1 : 0;
}

uint32_t form_range_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_press: return pressed(node, argument);
    case sdk_event_release: return released(node, argument);
    case sdk_event_key: return keyed(node, argument);
    default: return 0;
    }
}
