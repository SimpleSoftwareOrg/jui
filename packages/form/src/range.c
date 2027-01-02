#include "parts.h"

enum {
    separator_bytes = 3,
    range_separator_bytes = 11,
    held_day = 0x100000,
    held_previous = 0x400000,
    held_next = 0x800000,
    field_held = 0x1000000,
    outside_held = 0x2000000
};

static const uint8_t range_separator[] = " - last day";

static bool opened(SdkNode node) {
    return sdk_number(node, form_date_range_picker_open) != 0;
}

static uint32_t pending(SdkNode node) {
    return opened(node) && sdk_focused(node) != 0 ? sdk_mark(node) : 0;
}

static void forget(SdkNode node) {
    sdk_set_state(node, 0);
    sdk_set_mark(node, 0);
}

static uint32_t cursor(SdkNode node) {
    uint32_t moved = sdk_state(node) & form_serial_mask;
    uint32_t start = form_serial_in(node, form_date_range_picker_start);
    uint32_t least = form_serial_in(node, form_date_range_picker_min);
    uint32_t most = form_serial_in(node, form_date_range_picker_max);
    if (moved != 0) {
        return moved;
    }
    if (start != 0) {
        return start;
    }
    uint32_t today = form_serial(form_today());
    return form_more(least, most != 0 ? form_less(today, most) : today);
}

static FormDayMarks marks_of(SdkNode node) {
    uint32_t cursor_day = cursor(node);
    uint32_t saved_first = form_serial_in(node, form_date_range_picker_start);
    uint32_t saved_end = form_serial_in(node, form_date_range_picker_end);
    uint32_t chosen = pending(node);
    bool picking = chosen != 0;
    uint32_t chosen_end = saved_end != 0 && saved_first != 0 ? saved_end : saved_first;
    uint32_t first = picking ? chosen : saved_first;
    uint32_t last = picking ? cursor_day : saved_end;
    last = last != 0 && first != 0 ? last : first;
    FormDayMarks marks = {form_month_start(cursor_day), form_less(first, last), form_more(first, last), cursor_day, 0, 0, sdk_slot_count, false, picking,
                          false, form_week_start(node, form_date_range_picker_first_day_of_week), 0, cursor_day, 0,
                          form_less(saved_first, chosen_end), form_more(saved_first, chosen_end)};
    marks.least = form_serial_in(node, form_date_range_picker_min);
    marks.most = form_serial_in(node, form_date_range_picker_max);
    marks.ring = sdk_focus_visible(node) != 0;
    marks.column = form_calendar_column(sdk_width(sdk_child_size(node)));
    return marks;
}

static void put_slot(SdkNode node, uint32_t slot) {
    for (uint32_t i = 0; i < form_date_bytes; i++) {
        uint32_t byte = sdk_text_byte(node, slot, i);
        if (byte == sdk_byte_end) {
            return;
        }
        (void)sdk_scratch_put(byte);
    }
}

static bool put_saved(SdkNode node) {
    sdk_scratch_clear();
    if (sdk_text_length(node, form_date_range_picker_start) == 0) {
        return false;
    }
    put_slot(node, form_date_range_picker_start);
    form_put_bytes(range_separator, separator_bytes);
    put_slot(node, form_date_range_picker_end);
    return true;
}

static void put_range(SdkNode node) {
    uint32_t chosen = pending(node);
    if (chosen != 0) {
        form_scratch_date(chosen);
        form_put_bytes(range_separator, range_separator_bytes);
    } else if (!put_saved(node)) {
        sdk_scratch_clear();
    }
}

static bool two_lines(SdkNode node, uint32_t width) {
    if (!put_saved(node)) {
        put_range(node);
    }
    uint32_t taken = sdk_token(sdk_token_control_padding) * form_halves + sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap);
    return sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_body, sdk_pack_mask)) + taken > width;
}

static uint32_t field_height(SdkNode node, uint32_t width) {
    uint32_t second = two_lines(node, width) ? sdk_token(sdk_token_line_height_body) : 0;
    return form_field_line(node, form_date_range_picker_label) + sdk_token(sdk_token_control_height) + second;
}

static uint32_t grid_top(SdkNode node, uint32_t width) {
    return field_height(node, width) + sdk_token(sdk_token_gap);
}

SdkSize form_range_measure(SdkNode node, SdkSize max) {
    SdkSize field = form_field_measure(node, form_date_range_picker_label, max);
    if (!opened(node)) {
        return sdk_size(sdk_width(field), field_height(node, sdk_width(field)));
    }
    SdkSize grid = form_month_size(form_fill(max, sdk_pack_mask));
    uint32_t across = form_more(sdk_width(field), sdk_width(grid));
    return sdk_size(across, grid_top(node, across) + sdk_height(grid));
}

static void draw_line(SdkNode node, SdkPoint inside, uint32_t style) {
    sdk_text_draw_width(node, sdk_ref_scratch, inside, style);
}

static void draw_two_lines(SdkNode node, SdkPoint inside, uint32_t style) {
    uint32_t chosen = pending(node);
    sdk_scratch_clear();
    if (chosen != 0) {
        form_scratch_date(chosen);
    } else {
        put_slot(node, form_date_range_picker_start);
    }
    form_put_bytes(range_separator, form_halves);
    draw_line(node, inside, style);
    sdk_scratch_clear();
    if (chosen != 0) {
        form_put_bytes(range_separator + separator_bytes, range_separator_bytes - separator_bytes);
    } else {
        put_slot(node, form_date_range_picker_end);
    }
    draw_line(node, sdk_point(sdk_left(inside), sdk_top(inside) + sdk_token(sdk_token_line_height_body)), style);
}

static void draw_range(SdkNode node, SdkPoint inside, uint32_t width) {
    uint32_t edges = sdk_token(sdk_token_control_padding) * form_halves;
    uint32_t inner = width > edges ? width - edges : 0;
    uint32_t style = sdk_style_body | sdk_text_one_line | inner << sdk_text_width_shift;
    if (!two_lines(node, width)) {
        put_range(node);
        draw_line(node, inside, style);
        return;
    }
    draw_two_lines(node, inside, style);
}

static uint32_t grid_hit(SdkNode node, SdkPoint where) {
    uint32_t width = sdk_width(sdk_child_size(node));
    uint32_t top = grid_top(node, width);
    if (!opened(node) || sdk_top(where) < top || sdk_left(where) >= form_calendar_column(width) * form_week_days) {
        return form_hit_none;
    }
    FormDayMarks marks = marks_of(node);
    return form_month_hit(&marks, sdk_point(sdk_left(where), sdk_top(where) - top));
}

static void paint_grid(SdkNode node, SdkPoint point, uint32_t width, FormDayMarks *marks) {
    SdkPoint corner = sdk_point(sdk_left(point), sdk_top(point) + grid_top(node, width));
    SdkPoint where = sdk_hover_point(node);
    if (where != sdk_hover_none && sdk_top(where) < field_height(node, width)) {
        sdk_hover_takes(node, 1);
    } else if (where != sdk_hover_none) {
        form_month_point(node, marks, grid_hit(node, where));
    }
    sdk_rect(corner, form_month_size(width), sdk_box_card);
    form_month_paint(node, corner, marks);
}

static void paint_field(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize field = sdk_size(sdk_width(size), field_height(node, sdk_width(size)));
    SdkPoint inside = form_field_draw(node, form_date_range_picker_label, point, field);
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t right = sdk_left(point) + sdk_width(size) - form_less(sdk_width(size), icon + sdk_token(sdk_token_control_padding));
    uint32_t style = opened(node) ? sdk_style_link : sdk_style_body;
    draw_range(node, inside, sdk_width(size));
    sdk_icon(sdk_point(right, sdk_top(inside) + form_centered(sdk_token(sdk_token_line_height_body), icon)), sdk_size(icon, icon), form_icon_calendar, style);
}

static void announce_closed(SdkNode node) {
    sdk_a11y(node, sdk_role_button, form_date_range_picker_label);
    put_range(node);
    sdk_a11y_state(node, sdk_a11y_has_expanded, sdk_ref_scratch);
}

static void set_open(SdkNode node, bool open) {
    forget(node);
    sdk_history_quiet(node);
    sdk_write_flag(node, form_date_range_picker_open, open ? 1 : 0);
}

static void describe_pending(SdkNode node, uint32_t chosen) {
    form_scratch_date(chosen);
    form_put_bytes(range_separator, range_separator_bytes);
    sdk_a11y_description(node, sdk_ref_scratch);
}

void form_range_paint(SdkNode node, SdkPoint point, SdkSize size) {
    form_month_drop_pan(node);
    if (sdk_mark(node) != 0 && pending(node) == 0) {
        forget(node);
    }
    paint_field(node, point, size);
    if (opened(node)) {
        FormDayMarks marks = marks_of(node);
        paint_grid(node, point, sdk_width(size), &marks);
        sdk_focus(node, point, size);
        form_month_a11y(node, &marks, form_date_range_picker_label, sdk_a11y_has_expanded | sdk_a11y_expanded);
        uint32_t chosen = pending(node);
        if (chosen != 0) {
            describe_pending(node, chosen);
        }
        return;
    }
    sdk_focus(node, point, size);
    announce_closed(node);
}

static bool stands(SdkNode node, uint32_t slot, uint32_t serial) {
    return sdk_text_length(node, slot) == form_date_bytes && form_serial_in(node, slot) == serial;
}

static void write_range(SdkNode node, uint32_t next_start, uint32_t next_end) {
    bool wrote = sdk_writes(node, form_date_range_picker_start) != 0 && !stands(node, form_date_range_picker_start, next_start);
    if (wrote) {
        form_write_serial(node, form_date_range_picker_start, next_start, form_date_bytes);
    }
    if (!stands(node, form_date_range_picker_end, next_end)) {
        if (wrote) {
            sdk_history_join(node);
        }
        form_write_serial(node, form_date_range_picker_end, next_end, form_date_bytes);
    }
}

static void pick(SdkNode node, uint32_t serial) {
    FormDayMarks marks = marks_of(node);
    uint32_t first = pending(node);
    if (!form_allowed(&marks, serial)) {
        return;
    }
    if (first == 0) {
        sdk_set_mark(node, serial);
        sdk_set_state(node, serial);
        return;
    }
    uint32_t fixed = sdk_writes(node, form_date_range_picker_start) == 0 ? form_serial_in(node, form_date_range_picker_start) : 0;
    write_range(node, form_less(first, serial), form_more(fixed, form_more(first, serial)));
    set_open(node, false);
}

static uint32_t part_of(SdkNode node, SdkPoint where) {
    return sdk_top(where) < field_height(node, sdk_width(sdk_child_size(node))) ? field_held : grid_hit(node, where);
}

static bool outside_grid(SdkNode node, SdkPoint where) {
    uint32_t width = sdk_width(sdk_child_size(node));
    return sdk_left(where) >= form_calendar_column(width) * form_week_days || sdk_top(where) < grid_top(node, width);
}

static uint32_t pressed(SdkNode node, SdkPoint where) {
    uint32_t mouse = (uint32_t)form_pan_mouse << form_pan_shift;
    uint32_t keep = (sdk_state(node) & form_serial_mask) | mouse;
    uint32_t hit = part_of(node, where);
    if (hit == field_held) {
        sdk_set_state(node, keep | field_held);
    } else if (hit == form_hit_previous || hit == form_hit_next) {
        sdk_set_state(node, keep | (hit == form_hit_previous ? held_previous : held_next));
    } else if (hit != form_hit_none) {
        FormDayMarks marks = marks_of(node);
        sdk_set_state(node, form_allowed(&marks, hit) ? (hit | mouse | held_day) : keep);
    } else if (opened(node) && outside_grid(node, where)) {
        sdk_set_state(node, keep | outside_held);
    } else {
        sdk_set_state(node, keep);
    }
    return 1;
}

static void paged(SdkNode node, uint32_t state) {
    uint32_t serial = form_months_moved(cursor(node), (state & held_previous) != 0 ? -1 : 1);
    sdk_set_state(node, serial);
}

static uint32_t panned(SdkNode node, uint32_t argument) {
    int32_t delta = 0;
    uint32_t used = opened(node) ? form_month_pan(node, argument, &delta) : 0;
    if (delta != 0) {
        sdk_set_state(node, form_months_moved(cursor(node), delta) | ((uint32_t)form_pan_turned << form_pan_shift));
    }
    return used;
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t state = sdk_state(node);
    sdk_set_state(node, state & form_serial_mask);
    if (inside == 0) {
        return 1;
    }
    if ((state & field_held) != 0) {
        set_open(node, !opened(node));
    } else if ((state & outside_held) != 0) {
        forget(node);
    } else if ((state & held_day) != 0) {
        pick(node, state & form_serial_mask);
    } else if ((state & (held_previous | held_next)) != 0) {
        paged(node, state);
    }
    return 1;
}

static uint32_t closed_key(SdkNode node, uint32_t key) {
    bool activate = key == sdk_key_enter || key == sdk_key_space || key == sdk_key_down;
    if (activate) {
        set_open(node, true);
    }
    return activate ? 1 : 0;
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    sdk_set_state(node, (sdk_state(node) & form_serial_mask) | form_month_mouse(node));
    if (!opened(node)) {
        return closed_key(node, key);
    }
    if (key == sdk_key_escape) {
        set_open(node, false);
        return 1;
    }
    if (key == sdk_key_enter || key == sdk_key_space) {
        pick(node, cursor(node));
        return 1;
    }
    uint32_t next = form_cursor_moved(cursor(node), key, form_week_start(node, form_date_range_picker_first_day_of_week));
    if (next == 0 || next > form_serial_mask) {
        return 0;
    }
    sdk_set_state(node, next | form_month_mouse(node));
    return 1;
}

static uint32_t word_of(SdkNode node) {
    FormDayMarks marks = marks_of(node);
    bool day = (sdk_state(node) & held_day) != 0;
    return !opened(node) ? 1 : day ? 0 : form_month_word(&marks);
}

uint32_t form_range_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_part: return part_of(node, argument);
    case sdk_event_parts: return word_of(node);
    case sdk_event_press: return pressed(node, argument);
    case sdk_event_release: return released(node, argument);
    case sdk_event_scroll: return panned(node, argument);
    case sdk_event_context: return form_month_context(node);
    case sdk_event_key: return keyed(node, argument);
    default: return 0;
    }
}
