#include "parts.h"

enum {
    calendar_least = 36,
    title_rows = 2,
    month_letters = 3,
    weekday_letters = 3,
    weekday_short = 2,
    year_digits = 4,
    mark_side = 4,
    wide_day = 28,
    month_bytes = 7,
    icon_previous = 2,
    icon_next = 3,
    off_weekdays = 36,
    off_times = 57,
    len_times = 5,
    date_words_len = 62
};

static const uint8_t date_words[date_words_len] = "JanFebMarAprMayJunJulAugSepOctNovDecMonTueWedThuFriSatSunTimes";

uint32_t form_divider_thick(void) {
    return form_more(sdk_token(sdk_token_divider_thickness), 1);
}

uint32_t form_month_row_height(void) {
    return form_more(sdk_token(sdk_token_control_height), calendar_least);
}

uint32_t form_calendar_column(uint32_t width) {
    return form_more(form_less(form_month_row_height(), width / form_week_days), 1);
}

SdkSize form_month_size(uint32_t width) {
    return sdk_size(form_calendar_column(width) * form_week_days, form_month_row_height() * (form_month_rows + title_rows));
}

SdkSize form_week_size(uint32_t width) {
    return sdk_size(form_calendar_column(width) * form_week_days, form_month_row_height() * (1 + title_rows));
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
    if (used == form_date_bytes && form_date_parse(text, used, &date) && date.year > 0) {
        return form_serial(date);
    }
    if (used > 0) {
        sdk_unshown(node);
    }
    return 0;
}

void form_write_serial(SdkNode node, uint32_t slot, uint32_t serial, uint32_t length) {
    uint8_t text[form_date_bytes];
    form_date_format(form_date_of(serial), text);
    form_write_text(node, slot, text, length);
}

bool form_allowed(const FormDayMarks *marks, uint32_t serial) {
    return (marks->least == 0 || serial >= marks->least) && (marks->most == 0 || serial <= marks->most);
}

void form_scratch_date(uint32_t serial) {
    uint8_t text[form_date_bytes];
    form_date_format(form_date_of(serial), text);
    form_scratch_of(text, form_date_bytes);
}

void form_put_bytes(const uint8_t *text, uint32_t length) {
    for (uint32_t i = 0; i < length; i++) {
        (void)sdk_scratch_put(text[i]);
    }
}

void form_put_month(uint32_t month) {
    form_put_bytes(date_words + (month - 1) * month_letters, month_letters);
}

void form_put_weekday(uint32_t day, uint32_t letters) {
    form_put_bytes(date_words + off_weekdays + day % form_week_days * weekday_letters, letters);
}

void form_put_times(void) {
    sdk_scratch_clear();
    form_put_bytes(date_words + off_times, len_times);
}

void form_month_title(uint32_t shown) {
    uint8_t text[form_date_bytes];
    FormDate date = form_date_of(shown);
    form_date_format(date, text);
    sdk_scratch_clear();
    form_put_month(date.month);
    (void)sdk_scratch_put(' ');
    form_put_bytes(text, year_digits);
}

void form_centered_scratch(SdkNode node, SdkPoint cell, SdkSize box, uint32_t style) {
    SdkSize text = sdk_text_size(node, sdk_ref_scratch, style, 0);
    uint32_t left = sdk_left(cell) + form_centered(sdk_width(box), sdk_width(text));
    SdkPoint point = sdk_point(left, sdk_top(cell) + form_centered(sdk_height(box), sdk_height(text)));
    sdk_text_draw_width(node, sdk_ref_scratch, point, style | sdk_text_one_line | sdk_text_uncut);
}

static void paint_arrow(SdkPoint cell, SdkSize box, uint32_t icon_id) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    SdkPoint corner = sdk_point(sdk_left(cell) + form_centered(sdk_width(box), icon), sdk_top(cell) + form_centered(sdk_height(box), icon));
    sdk_icon(corner, sdk_size(icon, icon), icon_id, sdk_style_caption);
}

void form_calendar_icon(SdkPoint point, uint32_t width, uint32_t inside_top, uint32_t style) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t right = sdk_left(point) + width - form_less(width, icon + sdk_token(sdk_token_control_padding));
    uint32_t top = inside_top + form_centered(sdk_token(sdk_token_line_height_body), icon);
    sdk_icon(sdk_point(right, top), sdk_size(icon, icon), form_icon_calendar, style);
}

void form_paint_turn(SdkPoint cell, SdkSize box, uint32_t turn, uint32_t pointed) {
    if (pointed == turn) {
        sdk_rect(cell, box, sdk_box_button_borderless | (uint32_t)sdk_variant_hover << sdk_variant_shift);
    }
    paint_arrow(cell, box, turn == form_hit_previous ? icon_previous : icon_next);
}

bool form_month_cramped(uint32_t column) {
    return column < sdk_width(sdk_value_size(wide_day, 0, sdk_style_body));
}

static void paint_heading(SdkNode node, const FormDayMarks *marks, SdkPoint point) {
    uint32_t side = form_month_row_height();
    uint32_t column = marks->column;
    SdkSize box = sdk_size(column, side);
    form_month_title(marks->shown);
    form_centered_scratch(node, point, sdk_size(column * form_week_days, side), sdk_style_strong);
    form_paint_turn(point, box, form_hit_previous, marks->pointed);
    form_paint_turn(sdk_point(sdk_left(point) + column * (form_week_days - 1), sdk_top(point)), box, form_hit_next, marks->pointed);
    for (uint32_t day = 0; day < form_week_days; day++) {
        sdk_scratch_clear();
        form_put_weekday(day + marks->start, form_month_cramped(column - sdk_token(sdk_token_gap)) ? 1 : weekday_short);
        form_centered_scratch(node, sdk_point(sdk_left(point) + day * column, sdk_top(point) + side), box, sdk_style_caption);
    }
}

void form_marks_range(FormDayMarks *marks, uint32_t first, uint32_t end, uint32_t cursor_flags) {
    uint32_t cursor_day = cursor_flags & form_serial_mask;
    bool picking = (cursor_flags & form_mark_picking) != 0;
    bool weekly = (cursor_flags & form_mark_weekly) != 0;
    uint32_t chosen_end = end != 0 && first != 0 ? end : first;
    uint32_t last = picking ? cursor_day : end;
    last = last != 0 && first != 0 ? last : first;
    *marks = (FormDayMarks){form_month_start(cursor_day), form_less(first, last), form_more(first, last), cursor_day, 0, 0, sdk_slot_count,
                            false, picking, weekly, 0, 0, cursor_day, 0, form_less(first, chosen_end), form_more(first, chosen_end)};
}

static bool stands(SdkNode node, uint32_t slot, uint32_t serial) {
    return sdk_text_length(node, slot) == form_date_bytes && form_serial_in(node, slot) == serial;
}

static void write_range(SdkNode node, uint32_t slots, uint32_t next_start, uint32_t next_end) {
    uint32_t start_slot = slots & UINT8_MAX, end_slot = slots >> form_slot_shift & UINT8_MAX;
    bool wrote = !stands(node, start_slot, next_start);
    if (wrote) {
        form_write_serial(node, start_slot, next_start, form_date_bytes);
    }
    if (!stands(node, end_slot, next_end)) {
        if (wrote) {
            sdk_history_join(node);
        }
        form_write_serial(node, end_slot, next_end, form_date_bytes);
    }
}

bool form_range_picking(SdkNode node, uint32_t slot) {
    uint32_t picked = sdk_anchor(node);
    return picked != 0 && stands(node, slot, picked);
}

bool form_range_pick(SdkNode node, uint32_t serial, uint32_t slots) {
    if (!form_range_picking(node, slots & UINT8_MAX)) {
        write_range(node, slots, serial, serial);
        sdk_set_anchor(node, serial);
        return false;
    }
    uint32_t first = sdk_anchor(node);
    sdk_set_anchor(node, 0);
    write_range(node, slots, form_less(first, serial), form_more(first, serial));
    return true;
}

uint32_t form_month_inset(SdkNode node) {
    uint32_t width = sdk_width(sdk_child_size(node));
    return form_centered(width, form_calendar_column(width) * form_week_days);
}

static uint32_t band_box(const FormDayMarks *marks) {
    return marks->preview ? sdk_box_placeholder : sdk_box_selection;
}

static uint32_t day_box(uint32_t serial, const FormDayMarks *marks) {
    uint32_t anchor = marks->first == marks->end ? marks->last : marks->first;
    bool ends = marks->preview ? serial == anchor : serial == marks->first || serial == marks->last;
    if (marks->first == 0 || serial < marks->first || serial > marks->last) {
        return form_allowed(marks, serial) ? sdk_box_count : sdk_box_button_borderless | sdk_variant_disabled << sdk_variant_shift;
    }
    return ends ? sdk_box_button_primary : band_box(marks);
}

void form_paint_outline(SdkPoint cell, SdkSize size, uint32_t box) {
    uint32_t thin = sdk_token(sdk_token_border_width);
    SdkSize across = sdk_size(sdk_width(size), thin);
    SdkSize down = sdk_size(thin, sdk_height(size));
    sdk_rect(cell, across, box);
    sdk_rect(sdk_point(sdk_left(cell), sdk_top(cell) + sdk_height(size) - thin), across, box);
    sdk_rect(cell, down, box);
    sdk_rect(sdk_point(sdk_left(cell) + sdk_width(size) - thin, sdk_top(cell)), down, box);
}

static void paint_pointed(SdkPoint cell, SdkSize size, uint32_t box, bool open_end) {
    uint32_t hover = (uint32_t)sdk_variant_hover << sdk_variant_shift;
    if (box == sdk_box_button_primary || box == sdk_box_count) {
        sdk_rect(cell, size, (box == sdk_box_count ? sdk_box_button_borderless : box) | hover);
    } else if (open_end) {
        sdk_rect(cell, size, sdk_box_button | hover);
    } else {
        sdk_rect(cell, size, box);
        form_paint_outline(cell, size, sdk_box_button_primary | hover);
    }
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

static void paint_mark(SdkPoint cell, SdkSize size, uint32_t box) {
    uint32_t left = sdk_left(cell) + form_centered(sdk_width(size), mark_side);
    SdkPoint dot = sdk_point(left, sdk_top(cell) + sdk_height(size) - mark_side * form_halves);
    sdk_rect(dot, sdk_size(mark_side, mark_side), box == sdk_box_button_primary ? sdk_box_surface : sdk_box_button_primary);
}

static void paint_box(SdkPoint cell, SdkSize size, uint32_t box, const FormDayMarks *hovered) {
    if (hovered != 0) {
        paint_pointed(cell, size, box, hovered->preview);
    } else if (box != sdk_box_count) {
        sdk_rect(cell, size, box);
    }
}

void form_day_mark(SdkNode node, const FormDayCell *cell, const FormDayMarks *marks, uint32_t height) {
    if (marked(node, marks, cell->serial)) {
        paint_mark(cell->point, sdk_size(marks->column, height), cell->box);
    }
}

static uint32_t paint_cell(SdkPoint cell, SdkSize size, uint32_t serial, const FormDayMarks *marks) {
    uint32_t box = day_box(serial, marks);
    bool ringed = form_month_cramped(marks->column) && box == sdk_box_button_primary;
    box = ringed ? sdk_box_selection : box;
    paint_box(cell, size, box, serial == marks->pointed ? marks : 0);
    if (ringed) {
        form_paint_outline(cell, size, sdk_box_button_primary);
    }
    if (marks->ring && serial == marks->cursor) {
        sdk_rect(cell, size, sdk_box_focus_ring);
    }
    return box;
}

static void paint_day(SdkNode node, uint32_t serial, SdkPoint cell, const FormDayMarks *marks) {
    SdkSize size = sdk_size(marks->column, form_month_row_height());
    uint32_t box = paint_cell(cell, size, serial, marks);
    form_day_mark(node, &(FormDayCell){cell, serial, box, marks->column}, marks, form_month_row_height());
    uint32_t day = serial - marks->shown + 1;
    uint32_t style = day_style(box, form_allowed(marks, serial));
    if (style == sdk_style_body && form_month_cramped(marks->column)) {
        style = sdk_style_caption;
    }
    SdkSize digits = sdk_value_size((int32_t)day, 0, style);
    SdkPoint text = sdk_point(sdk_left(cell) + form_centered(sdk_width(size), sdk_width(digits)),
                              sdk_top(cell) + form_centered(sdk_height(size), sdk_height(digits)));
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
    bool inside = marks->chosen_first != 0 && serial >= marks->chosen_first && serial <= marks->chosen_last;
    uint32_t flags = sdk_a11y_has_selected | (inside ? sdk_a11y_selected : 0);
    flags |= form_allowed(marks, serial) ? 0 : sdk_a11y_disabled;
    return flags | (serial == marks->cursor ? sdk_a11y_active : 0);
}

static void week_a11y(SdkNode node, uint32_t week, SdkPoint start, SdkSize size) {
    uint32_t entry = sdk_a11y_row(node, week, 0, sdk_role_row);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, start, size);
    sdk_a11y_row_position(entry, sdk_axis_vertical, week + 1, 0);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, 0, form_week_days);
}

uint32_t form_day_a11y(SdkNode node, SdkPoint point, uint32_t serial_height, const FormDayMarks *marks) {
    uint32_t serial = serial_height & form_serial_mask, height = serial_height >> form_height_shift;
    uint32_t slot = leading(marks, form_date_of(marks->shown)) + serial - marks->shown;
    uint32_t column = slot % form_week_days;
    uint32_t week = slot / form_week_days + 1;
    if (column == 0 || serial == marks->shown) {
        SdkPoint start = sdk_point(sdk_left(point) - column * marks->column, sdk_top(point));
        week_a11y(node, week, start, sdk_size(marks->column * form_week_days, height));
    }
    uint32_t entry = sdk_a11y_row(node, week, column + 1, sdk_role_cell);
    if (entry == sdk_node_none) {
        return sdk_node_none;
    }
    sdk_a11y_row_box(entry, point, sdk_size(marks->column, height));
    sdk_a11y_row_position(entry, sdk_axis_vertical, week + 1, 0);
    sdk_a11y_row_position(entry, sdk_axis_horizontal, column + 1, form_week_days);
    sdk_a11y_row_state(entry, day_flags(serial, marks));
    return entry;
}

static void day_a11y(SdkNode node, uint32_t serial, SdkPoint point, const FormDayMarks *marks) {
    uint32_t entry = form_day_a11y(node, point, serial | form_month_row_height() << form_height_shift, marks);
    if (entry != sdk_node_none) {
        form_scratch_date(serial);
        sdk_a11y_row_text(entry, sdk_ref_scratch);
    }
}

static void paint_arrows(SdkNode node, SdkPoint point, SdkSize box, uint32_t weekly);

void form_month_paint(SdkNode node, SdkPoint point, const FormDayMarks *marks) {
    uint32_t side = form_month_row_height();
    FormDate month = form_date_of(marks->shown);
    uint32_t first = leading(marks, month);
    paint_arrows(form_is_pane(node) ? sdk_parent(node) : node, point, sdk_size(marks->column, side), marks->week ? form_mark_weekly : 0);
    paint_heading(node, marks, point);
    for (uint32_t day = 0; day < form_days_in_month(month.year, month.month); day++) {
        uint32_t slot = first + day;
        uint32_t row = marks->week ? 0 : slot / form_week_days;
        SdkPoint cell = sdk_point(sdk_left(point) + slot % form_week_days * marks->column, sdk_top(point) + (row + title_rows) * side);
        if (!marks->week || slot / form_week_days == cursor_row(marks, first)) {
            paint_day(node, marks->shown + day, cell, marks);
            day_a11y(node, marks->shown + day, cell, marks);
        }
    }
}

static void form_month_arrow(SdkNode node, SdkPoint point, SdkSize box, uint32_t hit_flags) {
    uint32_t hit = hit_flags & (form_hit_previous | form_hit_next);
    uint32_t entry = sdk_a11y_row(node, 0, form_week_days + hit, sdk_role_button);
    if (entry == sdk_node_none) {
        return;
    }
    sdk_a11y_row_box(entry, point, box);
    sdk_scratch_clear();
    form_entry_put_month_turn(hit == form_hit_previous, (hit_flags & form_mark_weekly) != 0);
    sdk_a11y_row_text(entry, sdk_ref_scratch);
}

static void paint_arrows(SdkNode node, SdkPoint point, SdkSize box, uint32_t weekly) {
    form_month_arrow(node, point, box, form_hit_previous | weekly);
    form_month_arrow(node, sdk_point(sdk_left(point) + sdk_width(box) * (form_week_days - 1), sdk_top(point)), box, form_hit_next | weekly);
}

void form_month_arrows(SdkNode node, SdkPoint point, SdkSize box) {
    paint_arrows(node, point, box, 0);
}

void form_month_a11y(SdkNode node, const FormDayMarks *marks, uint32_t label, uint32_t flags) {
    if (label == sdk_slot_count) {
        form_month_title(marks->shown);
        label = sdk_ref_scratch;
    }
    sdk_a11y(node, sdk_role_grid, label);
    form_scratch_date(marks->cursor);
    sdk_a11y_state(node, flags, sdk_ref_scratch);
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

uint32_t form_month_turn(SdkNode node, uint32_t next, uint32_t keep) {
    if (next == 0 || next > form_serial_mask) {
        return 0;
    }
    sdk_set_state(node, (sdk_state(node) & keep) | next);
    return 1;
}

uint32_t form_month_word(const FormDayMarks *marks) {
    uint32_t first = leading(marks, form_date_of(marks->shown));
    uint32_t week = marks->week ? cursor_row(marks, first) : 0;
    return (marks->shown + week * form_week_days) * form_week_days + first;
}

uint32_t form_month_hit(const FormDayMarks *marks, SdkPoint where) {
    uint32_t row = sdk_top(where) / form_month_row_height();
    uint32_t column = form_less(sdk_left(where) / marks->column, form_week_days - 1);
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

void form_month_point(SdkNode node, FormDayMarks *marks, uint32_t hit) {
    bool day = hit > form_hit_next;
    if (hit == form_hit_none || (day && !form_allowed(marks, hit))) {
        sdk_hover_takes(node, 0);
        return;
    }
    sdk_hover_takes(node, 1);
    marks->pointed = hit;
    if (day && marks->preview && marks->first != 0) {
        uint32_t anchor = marks->first == marks->end ? marks->last : marks->first;
        marks->first = form_less(anchor, hit);
        marks->last = form_more(anchor, hit);
        marks->end = hit;
    }
}
