#include "parts.h"

enum {
    month_bytes = 7,
    held_day = 0x100000,
    picking_end = 0x200000,
    held_previous = 0x400000,
    held_next = 0x800000,
    kept = form_serial_mask | picking_end
};

static bool ranged(SdkNode node) {
    return sdk_number(node, form_calendar_mode) == form_calendar_mode_range;
}

static bool weekly(SdkNode node) {
    return sdk_number(node, form_calendar_view) == form_calendar_view_week;
}

static uint32_t resting(SdkNode node) {
    uint32_t chosen = form_serial_in(node, form_calendar_value);
    uint32_t month = form_serial_in(node, form_calendar_month);
    if (month != 0 && (chosen == 0 || form_month_start(chosen) != month)) {
        return month;
    }
    if (chosen != 0) {
        return chosen;
    }
    uint32_t today = form_serial_in(node, form_calendar_today);
    return today != 0 ? today : form_serial(form_today());
}

static uint32_t cursor(SdkNode node) {
    uint32_t moved = sdk_state(node) & form_serial_mask;
    return moved != 0 ? moved : resting(node);
}

static FormDayMarks marks_of(SdkNode node) {
    uint32_t cursor_day = cursor(node);
    uint32_t first = form_serial_in(node, form_calendar_value);
    uint32_t end = ranged(node) ? form_serial_in(node, form_calendar_range_end) : 0;
    bool picking = (sdk_state(node) & picking_end) != 0;
    uint32_t chosen_end = end != 0 && first != 0 ? end : first;
    uint32_t last = picking ? cursor_day : end;
    last = last != 0 && first != 0 ? last : first;
    FormDayMarks marks = {form_month_start(cursor_day), form_less(first, last), form_more(first, last), cursor_day, 0, 0, form_calendar_marked, false, picking,
                          weekly(node), form_week_start(node, form_calendar_first_day_of_week), 0, cursor_day, 0,
                          form_less(first, chosen_end), form_more(first, chosen_end)};
    marks.least = form_serial_in(node, form_calendar_min);
    marks.most = form_serial_in(node, form_calendar_max);
    marks.ring = sdk_focus_visible(node) != 0;
    uint32_t width = sdk_width(sdk_child_size(node));
    marks.column = form_entries_active(node) ? form_entries_column(node, width) : form_calendar_column(width);
    return marks;
}

static uint32_t grid_hit(SdkNode node, const FormDayMarks *marks, SdkPoint where) {
    bool entries = form_entries_active(node);
    uint32_t inset = entries ? form_entries_inset(node) : form_month_inset(node);
    SdkPoint local = sdk_left(where) >= inset ? sdk_point(sdk_left(where) - inset, sdk_top(where)) : 0;
    uint32_t hit = sdk_left(where) >= inset ? (entries ? form_entries_hit(node, marks, local) : form_month_hit(marks, local)) : form_hit_none;
    return hit > form_hit_next && sdk_writes(node, form_calendar_value) == 0 ? form_hit_none : hit;
}

SdkSize form_calendar_measure(SdkNode node, SdkSize max) {
    if (form_entries_active(node)) {
        return form_entries_measure(node, max);
    }
    uint32_t width = form_fill(max, sdk_pack_mask);
    return weekly(node) ? form_week_size(width) : form_month_size(width);
}

void form_calendar_paint(SdkNode node, SdkPoint point, SdkSize size) {
    FormDayMarks marks = marks_of(node);
    SdkPoint where = sdk_hover_point(node);
    if (where != sdk_hover_none) {
        form_month_point(node, &marks, grid_hit(node, &marks, where));
    }
    sdk_rect(point, size, sdk_box_card);
    if (form_entries_active(node)) {
        form_entries_paint(node, point, size, &marks);
        return;
    }
    form_hide_from(node, 0);
    form_month_paint(node, sdk_point(sdk_left(point) + form_month_inset(node), sdk_top(point)), &marks);
    sdk_focus(node, point, size);
    form_month_a11y(node, &marks, sdk_slot_count, sdk_writes(node, form_calendar_value) != 0 ? 0 : sdk_a11y_read_only);
}

static void finish(SdkNode node, uint32_t state) {
    sdk_set_state(node, state);
    (void)sdk_action(node, form_calendar_action);
}

static void choose_range(SdkNode node, uint32_t serial) {
    uint32_t first = form_serial_in(node, form_calendar_value);
    if ((sdk_state(node) & picking_end) == 0 || first == 0) {
        form_write_serial(node, form_calendar_value, serial, form_date_bytes);
        form_write_serial(node, form_calendar_range_end, serial, form_date_bytes);
        sdk_set_state(node, serial | picking_end);
        return;
    }
    form_write_serial(node, form_calendar_value, form_less(first, serial), form_date_bytes);
    form_write_serial(node, form_calendar_range_end, form_more(first, serial), form_date_bytes);
    finish(node, serial);
}

static void choose(SdkNode node, uint32_t serial) {
    FormDayMarks marks = marks_of(node);
    if (!form_allowed(&marks, serial) || sdk_writes(node, form_calendar_value) == 0) {
        return;
    }
    if (ranged(node)) {
        choose_range(node, serial);
        return;
    }
    form_write_serial(node, form_calendar_value, serial, form_date_bytes);
    finish(node, serial);
}

static void moved_to(SdkNode node, uint32_t serial) {
    uint32_t before = cursor(node);
    sdk_set_state(node, (sdk_state(node) & picking_end) | serial);
    if (form_month_start(before) != form_month_start(serial)) {
        form_write_serial(node, form_calendar_month, serial, month_bytes);
        (void)sdk_action(node, form_calendar_action);
    }
}

static uint32_t pressed_on(SdkNode node, SdkPoint where) {
    FormDayMarks marks = marks_of(node);
    uint32_t hit = grid_hit(node, &marks, where);
    uint32_t keep = sdk_state(node) & kept;
    if (hit == form_hit_previous || hit == form_hit_next) {
        sdk_set_state(node, keep | (hit == form_hit_previous ? held_previous : held_next));
    } else if (hit != form_hit_none) {
        sdk_set_state(node, (keep & picking_end) | hit | held_day);
    }
    return 1;
}

static uint32_t part_of(SdkNode node, SdkPoint where) {
    FormDayMarks marks = marks_of(node);
    return grid_hit(node, &marks, where);
}

static uint32_t released_on(SdkNode node, uint32_t inside) {
    uint32_t state = sdk_state(node);
    sdk_set_state(node, state & kept);
    if (inside != 0 && (state & held_day) != 0) {
        choose(node, state & form_serial_mask);
    } else if (inside != 0 && (state & (held_previous | held_next)) != 0) {
        moved_to(node, form_months_moved(cursor(node), (state & held_previous) != 0 ? -1 : 1));
    }
    return 1;
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    if (key == sdk_key_escape && (sdk_state(node) & picking_end) != 0) {
        sdk_set_state(node, sdk_state(node) & form_serial_mask);
        return 1;
    }
    uint32_t next = form_cursor_moved(cursor(node), key, form_week_start(node, form_calendar_first_day_of_week));
    if (next == 0 || next > form_serial_mask) {
        return 0;
    }
    moved_to(node, next);
    return 1;
}

static uint32_t word_of(SdkNode node) {
    FormDayMarks marks = marks_of(node);
    return (sdk_state(node) & held_day) != 0 ? 0 : form_month_word(&marks);
}

uint32_t form_calendar_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_part) {
        return part_of(node, argument);
    }
    if (kind == sdk_event_parts) {
        return word_of(node);
    }
    if (kind == sdk_event_press) {
        return pressed_on(node, argument);
    }
    if (kind == sdk_event_release) {
        return released_on(node, argument);
    }
    if (form_activates(kind, argument)) {
        choose(node, cursor(node));
        return 1;
    }
    if (kind == sdk_event_key && sdk_focused(node) == 0) {
        return 0;
    }
    return kind == sdk_event_key ? keyed(node, argument) : 0;
}
