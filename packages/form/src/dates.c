#include "parts.h"

enum {
    calendar_least = 36,
    title_rows = 2,
    month_letters = 3,
    weekday_letters = 2,
    year_digits = 4,
    mark_side = 4,
    month_bytes = 7,
    icon_previous = 2,
    icon_next = 3
};

static const uint8_t month_names[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
static const uint8_t weekday_names[] = "MoTuWeThFrSaSu";

uint32_t form_calendar_cell(void) {
    uint32_t control = sdk_token(sdk_token_control_height);
    return control > calendar_least ? control : calendar_least;
}

SdkSize form_month_size(void) {
    return sdk_size(form_calendar_cell() * form_week_days, form_calendar_cell() * (form_month_rows + title_rows));
}

SdkSize form_week_size(void) {
    return sdk_size(form_calendar_cell() * form_week_days, form_calendar_cell() * (1 + title_rows));
}

static uint32_t cursor_row(const FormDayMarks *marks, uint32_t first) {
    return (first + marks->cursor - marks->shown) / form_week_days;
}

uint32_t form_serial_in(SdkNode node, uint32_t slot) {
    uint8_t text[form_date_bytes];
    FormDate date = {0, 0, 0};
    uint32_t used = form_read_text(node, slot, text, form_date_bytes);
    if (used == month_bytes) {
        text[month_bytes] = '-';
        text[month_bytes + 1] = '0';
        text[month_bytes + form_halves] = '1';
        used = form_date_bytes;
    }
    return used == form_date_bytes && form_date_parse(text, used, &date) && date.year > 0 ? form_serial(date) : 0;
}

void form_write_serial(SdkNode node, uint32_t slot, uint32_t serial, uint32_t length) {
    uint8_t text[form_date_bytes];
    (void)form_date_format(form_date_of(serial), text);
    form_write_text(node, slot, text, length);
}

bool form_allowed(const FormDayMarks *marks, uint32_t serial) {
    return (marks->least == 0 || serial >= marks->least) && (marks->most == 0 || serial <= marks->most);
}

void form_scratch_date(uint32_t serial) {
    uint8_t text[form_date_bytes];
    form_scratch_of(text, form_date_format(form_date_of(serial), text));
}

static void put_bytes(const uint8_t *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(text[i]);
    }
}

static void title_text(uint32_t shown) {
    uint8_t text[form_date_bytes];
    FormDate date = form_date_of(shown);
    (void)form_date_format(date, text);
    sdk_scratch_clear();
    put_bytes(month_names + (date.month - 1) * month_letters, month_letters);
    (void)sdk_scratch_put(' ');
    put_bytes(text, year_digits);
}

static void centered_scratch(SdkNode node, SdkPoint cell, SdkSize box, uint32_t style) {
    SdkSize text = sdk_text_size(node, sdk_ref_scratch, style, sdk_width(box));
    uint32_t left = sdk_left(cell) + form_centered(sdk_width(box), sdk_width(text));
    sdk_text_draw(node, sdk_ref_scratch, sdk_point(left, sdk_top(cell) + form_centered(sdk_height(box), sdk_height(text))), style);
}

static void paint_arrow(SdkPoint cell, uint32_t icon_id) {
    uint32_t side = form_calendar_cell();
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint corner = sdk_point(sdk_left(cell) + form_centered(side, icon), sdk_top(cell) + form_centered(side, icon));
    sdk_icon(corner, sdk_size(icon, icon), icon_id, sdk_style_caption);
}

static void paint_heading(SdkNode node, const FormDayMarks *marks, SdkPoint point) {
    uint32_t side = form_calendar_cell();
    title_text(marks->shown);
    centered_scratch(node, point, sdk_size(side * form_week_days, side), sdk_style_strong);
    paint_arrow(point, icon_previous);
    paint_arrow(sdk_point(sdk_left(point) + side * (form_week_days - 1), sdk_top(point)), icon_next);
    for (uint32_t day = 0; day < form_week_days; day++) {
        sdk_scratch_clear();
        put_bytes(weekday_names + (day + marks->start) % form_week_days * weekday_letters, weekday_letters);
        centered_scratch(node, sdk_point(sdk_left(point) + day * side, sdk_top(point) + side), sdk_size(side, side), sdk_style_caption);
    }
}

uint32_t form_month_inset(SdkNode node) {
    return form_centered(sdk_width(sdk_child_size(node)), sdk_width(form_month_size()));
}

static uint32_t band_box(const FormDayMarks *marks) {
    return marks->preview ? sdk_box_placeholder : sdk_box_selection;
}

static uint32_t day_box(uint32_t serial, const FormDayMarks *marks) {
    uint32_t anchor = marks->first == marks->cursor ? marks->last : marks->first;
    bool ends = marks->preview ? serial == anchor : serial == marks->first || serial == marks->last;
    if (marks->first == 0 || serial < marks->first || serial > marks->last) {
        return form_allowed(marks, serial) ? sdk_box_count : sdk_box_button_borderless | sdk_variant_disabled << sdk_variant_shift;
    }
    return ends ? sdk_box_button_primary : band_box(marks);
}

static uint32_t day_style(uint32_t box, bool allowed) {
    if (!allowed) {
        return sdk_style_placeholder;
    }
    return box == sdk_box_button_primary ? sdk_style_inverse : sdk_style_body;
}

static bool marked(SdkNode node, const FormDayMarks *marks, uint32_t serial) {
    if (marks->marked == sdk_slot_count) {
        return false;
    }
    form_scratch_date(serial);
    return sdk_list_contains(node, marks->marked, sdk_ref_scratch) != 0;
}

static void paint_mark(SdkPoint cell, uint32_t box) {
    uint32_t side = form_calendar_cell();
    SdkPoint dot = sdk_point(sdk_left(cell) + form_centered(side, mark_side), sdk_top(cell) + side - mark_side * form_halves);
    sdk_rect(dot, sdk_size(mark_side, mark_side), box == sdk_box_button_primary ? sdk_box_surface : sdk_box_button_primary);
}

static void paint_day(SdkNode node, uint32_t serial, SdkPoint cell, const FormDayMarks *marks) {
    uint32_t side = form_calendar_cell();
    uint32_t box = day_box(serial, marks);
    if (box != sdk_box_count) {
        sdk_rect(cell, sdk_size(side, side), box);
    }
    if (marks->ring && serial == marks->cursor) {
        sdk_rect(cell, sdk_size(side, side), sdk_box_focus_ring);
    }
    if (marked(node, marks, serial)) {
        paint_mark(cell, box);
    }
    uint32_t day = serial - marks->shown + 1;
    uint32_t style = day_style(box, form_allowed(marks, serial));
    SdkSize digits = sdk_value_size((int32_t)day, 0, style);
    SdkPoint text = sdk_point(sdk_left(cell) + form_centered(side, sdk_width(digits)), sdk_top(cell) + form_centered(side, sdk_height(digits)));
    sdk_value_draw((int32_t)day, 0, text, style);
}

uint32_t form_week_start(SdkNode node, uint32_t slot) {
    int32_t chosen = sdk_number(node, slot);
    return chosen > 0 && chosen <= (int32_t)form_week_days ? (uint32_t)chosen - 1 : 0;
}

static uint32_t leading(const FormDayMarks *marks, FormDate month) {
    return (form_weekday(month) + form_week_days - marks->start) % form_week_days;
}

static uint32_t day_flags(uint32_t serial, const FormDayMarks *marks) {
    bool inside = marks->first != 0 && serial >= marks->first && serial <= marks->last;
    uint32_t flags = inside ? sdk_a11y_selected : 0;
    flags |= form_allowed(marks, serial) ? 0 : sdk_a11y_disabled;
    return flags | (serial == marks->cursor ? sdk_a11y_active : 0);
}

static void week_a11y(SdkNode node, uint32_t week, SdkPoint start) {
    uint32_t entry = sdk_a11y_row(node, week, 0, sdk_role_row);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, start, sdk_size(form_calendar_cell() * form_week_days, form_calendar_cell()));
    sdk_a11y_row_position(entry, sdk_axis_vertical, week + 1, 0);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, 0, form_week_days);
}

static void day_a11y(SdkNode node, uint32_t serial, SdkPoint cell, const FormDayMarks *marks) {
    uint32_t side = form_calendar_cell();
    uint32_t slot = leading(marks, form_date_of(marks->shown)) + serial - marks->shown;
    uint32_t column = slot % form_week_days;
    if (column == 0 || serial == marks->shown) {
        week_a11y(node, slot / form_week_days + 1, sdk_point(sdk_left(cell) - column * side, sdk_top(cell)));
    }
    uint32_t entry = sdk_a11y_row(node, slot / form_week_days + 1, column + 1, sdk_role_cell);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, cell, sdk_size(side, side));
    sdk_a11y_row_position(entry, sdk_axis_horizontal, column + 1, form_week_days);
    form_scratch_date(serial);
    sdk_a11y_row_text(entry, sdk_ref_scratch);
    sdk_a11y_row_state(entry, day_flags(serial, marks));
}

void form_month_paint(SdkNode node, SdkPoint point, const FormDayMarks *marks) {
    uint32_t side = form_calendar_cell();
    FormDate month = form_date_of(marks->shown);
    uint32_t first = leading(marks, month);
    paint_heading(node, marks, point);
    for (uint32_t day = 0; day < form_days_in_month(month.year, month.month); day++) {
        uint32_t slot = first + day;
        uint32_t row = marks->week ? 0 : slot / form_week_days;
        SdkPoint cell = sdk_point(sdk_left(point) + slot % form_week_days * side, sdk_top(point) + (row + title_rows) * side);
        if (!marks->week || slot / form_week_days == cursor_row(marks, first)) {
            paint_day(node, marks->shown + day, cell, marks);
            day_a11y(node, marks->shown + day, cell, marks);
        }
    }
}

void form_month_a11y(SdkNode node, const FormDayMarks *marks) {
    uint32_t chosen = marks->cursor >= marks->first && marks->cursor <= marks->last && marks->first != 0 ? sdk_a11y_selected : 0;
    title_text(marks->shown);
    sdk_a11y(node, sdk_role_grid, sdk_ref_scratch);
    form_scratch_date(marks->cursor);
    sdk_a11y_state(node, sdk_a11y_has_selected | chosen, sdk_ref_scratch);
}

static uint32_t week_edge(uint32_t serial, uint32_t key, uint32_t start) {
    uint32_t weekday = (form_weekday(form_date_of(serial)) + form_week_days - start) % form_week_days;
    return key == sdk_key_home ? serial - weekday : serial + form_week_days - 1 - weekday;
}

static uint32_t paged(uint32_t serial, uint32_t key) {
    int32_t count = (sdk_modifiers() & sdk_modifier_shift) != 0 ? (int32_t)form_year_months : 1;
    return form_months_moved(serial, key == sdk_key_page_up ? -count : count);
}

uint32_t form_cursor_moved(uint32_t serial, uint32_t key, uint32_t start) {
    switch (key) {
    case sdk_key_left: return serial - 1;
    case sdk_key_right: return serial + 1;
    case sdk_key_up: return serial - form_week_days;
    case sdk_key_down: return serial + form_week_days;
    case sdk_key_home:
    case sdk_key_end: return week_edge(serial, key, start);
    case sdk_key_page_up:
    case sdk_key_page_down: return paged(serial, key);
    default: return 0;
    }
}

static uint32_t heading_hit(uint32_t column) {
    if (column == 0) {
        return form_hit_previous;
    }
    return column == form_week_days - 1 ? form_hit_next : form_hit_none;
}

uint32_t form_month_hit(const FormDayMarks *marks, SdkPoint where) {
    uint32_t row = sdk_top(where) / form_calendar_cell();
    uint32_t column = form_less(sdk_left(where) / form_calendar_cell(), form_week_days - 1);
    if (row == 0) {
        return heading_hit(column);
    }
    if (row < title_rows) {
        return form_hit_none;
    }
    FormDate month = form_date_of(marks->shown);
    uint32_t first = leading(marks, month);
    uint32_t week = marks->week ? cursor_row(marks, first) : row - title_rows;
    uint32_t slot = week * form_week_days + column;
    bool inside = slot >= first && slot - first < form_days_in_month(month.year, month.month);
    return inside ? marks->shown + slot - first : form_hit_none;
}
