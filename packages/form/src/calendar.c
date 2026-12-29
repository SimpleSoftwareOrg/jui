#include "parts.h"

enum {
    month_bytes = 7,
    swipe_distance = 48,
    pan_claim = 2,
    held_day = 0x100000,
    held_previous = 0x400000,
    held_next = 0x800000
};

static bool ranged(SdkNode node) {
    return sdk_number(node, form_calendar_mode) == form_calendar_mode_range;
}

static bool weekly(SdkNode node) {
    return sdk_number(node, form_calendar_view) == form_calendar_view_week;
}

uint32_t form_calendar_resting(SdkNode node) {
    uint32_t chosen = form_serial_in(node, form_calendar_value);
    uint32_t month = form_serial_in(node, form_calendar_month);
    if (month != 0 && (chosen == 0 || form_month_start(chosen) != month)) {
        return month;
    }
    if (chosen != 0) {
        return chosen;
    }
    uint32_t today = form_serial_in(node, form_calendar_today);
    uint32_t day = today != 0 ? today : form_serial(form_today());
    uint32_t least = form_serial_in(node, form_calendar_min);
    uint32_t most = form_serial_in(node, form_calendar_max);
    if (least != 0 && day < least) {
        return least;
    }
    return most != 0 && day > most ? most : day;
}

static uint32_t cursor(SdkNode node) {
    uint32_t moved = sdk_state(node) & form_serial_mask;
    return moved != 0 ? moved : form_calendar_resting(node);
}

static FormDayMarks marks_of(SdkNode node) {
    uint32_t cursor_day = cursor(node);
    uint32_t first = form_serial_in(node, form_calendar_value);
    uint32_t end = ranged(node) ? form_serial_in(node, form_calendar_range_end) : 0;
    bool picking = ranged(node) && form_range_picking(node, form_calendar_value);
    uint32_t flags = cursor_day | (picking ? form_mark_picking : 0) | (weekly(node) ? form_mark_weekly : 0);
    FormDayMarks marks;
    form_marks_range(&marks, first, end, flags);
    marks.marked = form_calendar_marked;
    marks.start = form_week_start(node, form_calendar_first_day_of_week);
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
    form_month_drop_pan(node);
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
    uint32_t slots = form_calendar_value | (uint32_t)form_calendar_range_end << form_slot_shift;
    if (form_range_pick(node, serial, slots)) {
        finish(node, serial);
    }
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
    sdk_set_state(node, serial | form_month_mouse(node));
    if (form_month_start(before) != form_month_start(serial)) {
        sdk_history_quiet(node);
        form_write_serial(node, form_calendar_month, serial, month_bytes);
        (void)sdk_action(node, form_calendar_action);
    }
}

static void set_pan(SdkNode node, uint32_t code) {
    sdk_set_state(node, (sdk_state(node) & form_serial_mask) | (code << form_pan_shift));
}

static int32_t pan_offset(uint32_t code, bool fresh, uint32_t argument) {
    int32_t size = (int32_t)(argument & sdk_pack_mask);
    int32_t step = (argument & sdk_scroll_back) != 0 ? -size : size;
    return fresh ? step : step + (code == form_pan_next ? pan_claim : -pan_claim);
}

static uint32_t pan_step(SdkNode node, uint32_t argument, int32_t *delta, uint32_t code) {
    uint32_t size = argument & sdk_pack_mask;
    bool fresh = sdk_pressed(node) != 0;
    int32_t total = pan_offset(code, fresh, argument);
    if ((total < 0 ? -total : total) >= swipe_distance) {
        *delta = total < 0 ? -1 : 1;
        return size;
    }
    if (!fresh || size < pan_claim) {
        return 0;
    }
    set_pan(node, (argument & sdk_scroll_back) != 0 ? form_pan_back : form_pan_next);
    return pan_claim;
}

uint32_t form_month_pan(SdkNode node, uint32_t argument, int32_t *delta) {
    *delta = 0;
    if ((argument & sdk_scroll_pan) == 0 || sdk_held(node) == 0 || sdk_hovered(node) != 0) {
        return 0;
    }
    uint32_t code = sdk_state(node) >> form_pan_shift;
    bool fresh = sdk_pressed(node) != 0;
    if (code == form_pan_mouse) {
        return 0;
    }
    if (!fresh && code == form_pan_turned) {
        return argument & sdk_pack_mask;
    }
    if (!fresh && code != form_pan_back && code != form_pan_next) {
        return 0;
    }
    return pan_step(node, argument, delta, code);
}

uint32_t form_month_mouse(SdkNode node) {
    uint32_t mouse = (uint32_t)form_pan_mouse << form_pan_shift;
    return sdk_held(node) != 0 && (sdk_state(node) >> form_pan_shift) == form_pan_mouse ? mouse : 0;
}

void form_month_drop_pan(SdkNode node) {
    uint32_t state = sdk_state(node);
    if (sdk_held(node) == 0 && (state >> form_pan_shift) != 0) {
        sdk_set_state(node, state & ((1U << form_pan_shift) - 1U));
    }
}

uint32_t form_month_context(SdkNode node) {
    uint32_t state = sdk_state(node);
    if ((state >> form_pan_shift) != form_pan_mouse) {
        sdk_set_state(node, state & ((1U << form_pan_shift) - 1U));
    }
    return 0;
}

static uint32_t week_moved(SdkNode node, uint32_t cur, int32_t step) {
    FormDate date = form_date_of(cur);
    uint32_t start = form_week_start(node, form_calendar_first_day_of_week);
    uint32_t col = (form_weekday(date) + form_week_days - start) % form_week_days;
    uint32_t days = form_days_in_month(date.year, date.month);
    if (step < 0) {
        return date.day > col + 1 ? cur - form_less(form_week_days, date.day - 1) : cur - date.day;
    }
    return date.day + form_week_days - 1 - col < days ? cur + form_less(form_week_days, days - date.day) : cur + days - date.day + 1;
}

static void step_view(SdkNode node, int32_t step) {
    uint32_t cur = cursor(node);
    uint32_t next = weekly(node) ? week_moved(node, cur, step) : form_months_moved(cur, step);
    if (next != 0 && next <= form_serial_mask) {
        moved_to(node, next);
    }
}

static uint32_t panned(SdkNode node, uint32_t argument) {
    int32_t delta = 0;
    uint32_t used = form_month_pan(node, argument, &delta);
    if (delta != 0) {
        step_view(node, delta);
        set_pan(node, form_pan_turned);
    }
    return used;
}

static uint32_t pressed_on(SdkNode node, SdkPoint where) {
    FormDayMarks marks = marks_of(node);
    uint32_t hit = grid_hit(node, &marks, where);
    uint32_t mouse = (uint32_t)form_pan_mouse << form_pan_shift;
    uint32_t keep = (sdk_state(node) & form_serial_mask) | mouse;
    if (hit == form_hit_previous || hit == form_hit_next) {
        sdk_set_state(node, keep | (hit == form_hit_previous ? held_previous : held_next));
    } else if (hit != form_hit_none && form_allowed(&marks, hit)) {
        sdk_set_state(node, hit | mouse | held_day);
    } else {
        sdk_set_state(node, keep);
    }
    return 1;
}

static uint32_t part_of(SdkNode node, SdkPoint where) {
    FormDayMarks marks = marks_of(node);
    return grid_hit(node, &marks, where);
}

static uint32_t released_on(SdkNode node, uint32_t inside) {
    uint32_t state = sdk_state(node);
    sdk_set_state(node, state & form_serial_mask);
    if (inside != 0 && (state & held_day) != 0) {
        choose(node, state & form_serial_mask);
    } else if (inside != 0 && (state & (held_previous | held_next)) != 0) {
        step_view(node, (state & held_previous) != 0 ? -1 : 1);
    }
    return 1;
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    sdk_set_state(node, (sdk_state(node) & form_serial_mask) | form_month_mouse(node));
    if (key == sdk_key_escape && ranged(node) && form_range_picking(node, form_calendar_value)) {
        sdk_set_anchor(node, 0);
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

static uint32_t activated(SdkNode node, uint32_t kind, uint32_t argument) {
    if (form_activates(kind, argument)) {
        sdk_set_state(node, sdk_state(node) & form_serial_mask);
        choose(node, cursor(node));
        return 1;
    }
    return kind == sdk_event_key && sdk_focused(node) != 0 ? keyed(node, argument) : 0;
}

uint32_t form_calendar_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_part: return part_of(node, argument);
    case sdk_event_parts: return word_of(node);
    case sdk_event_press: return pressed_on(node, argument);
    case sdk_event_release: return released_on(node, argument);
    case sdk_event_scroll: return panned(node, argument);
    case sdk_event_context: return form_month_context(node);
    default: return activated(node, kind, argument);
    }
}
