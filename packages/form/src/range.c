#include "parts.h"

enum {
    range_bytes = 24,
    held_day = 0x100000,
    picking_end = 0x200000,
    held_previous = 0x400000,
    held_next = 0x800000,
    field_held = 0x1000000,
    was_focused = 0x2000000,
    kept = form_serial_mask | picking_end | was_focused
};

static bool opened(SdkNode node) {
    return sdk_number(node, form_date_range_picker_open) != 0;
}

static void set_open(SdkNode node, bool open) {
    sdk_set_state(node, 0);
    sdk_write_flag(node, form_date_range_picker_open, open ? 1 : 0);
}

static bool stays_open(SdkNode node) {
    bool open = opened(node);
    bool focused = sdk_focused(node) != 0;
    uint32_t state = sdk_state(node);
    bool saw = (state & was_focused) != 0;
    bool fixed = sdk_writes(node, form_date_range_picker_open) == 0 && open;
    if (open && !focused && saw && !fixed) {
        set_open(node, false);
        return opened(node);
    }
    if (open && focused != saw) {
        sdk_set_state(node, focused ? state | was_focused : state & ~(uint32_t)was_focused);
    }
    return open;
}

void form_range_constrain(SdkNode node, SdkSize max) {
    if (stays_open(node) && max != 0) {
        sdk_overlay_children(node, sdk_overlay_anchored);
    }
}

static uint32_t cursor(SdkNode node) {
    uint32_t moved = sdk_state(node) & form_serial_mask;
    uint32_t start = form_serial_in(node, form_date_range_picker_start);
    uint32_t least = form_serial_in(node, form_date_range_picker_min);
    uint32_t fallback = least != 0 ? least : form_serial(form_today());
    if (moved != 0) {
        return moved;
    }
    return start != 0 ? start : fallback;
}

static FormDayMarks marks_of(SdkNode node) {
    SdkNode field = form_is_pane(node) ? sdk_parent(node) : node;
    uint32_t cursor_day = cursor(node);
    uint32_t first = form_serial_in(node, form_date_range_picker_start);
    uint32_t end = form_serial_in(node, form_date_range_picker_end);
    FormDayMarks marks;
    form_marks_range(&marks, first, end, cursor_day | ((sdk_state(node) & picking_end) != 0 ? form_mark_picking : 0));
    marks.start = form_week_start(node, form_date_range_picker_first_day_of_week);
    marks.least = form_serial_in(node, form_date_range_picker_min);
    marks.most = form_serial_in(node, form_date_range_picker_max);
    marks.ring = sdk_focus_visible(node) != 0;
    marks.column = form_calendar_column(sdk_width(sdk_child_size(field)));
    return marks;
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

static bool two_lines(SdkNode node, uint32_t width) {
    uint8_t text[range_bytes];
    form_scratch_of(text, range_text(node, text));
    uint32_t taken = sdk_token(sdk_token_control_padding) * form_halves + sdk_token(sdk_token_icon_size) + sdk_token(sdk_token_gap);
    return sdk_width(sdk_text_size(node, sdk_ref_scratch, sdk_style_body, sdk_pack_mask)) + taken > width;
}

static uint32_t field_height(SdkNode node, uint32_t width) {
    uint32_t second = two_lines(node, width) ? sdk_token(sdk_token_line_height_body) : 0;
    return form_field_height(node, form_date_range_picker_label) + second;
}

static uint32_t grid_top(SdkNode node, uint32_t width) {
    return field_height(node, width) + sdk_token(sdk_token_gap);
}

SdkSize form_range_measure(SdkNode node, SdkSize max) {
    SdkSize field = form_field_measure(node, form_date_range_picker_label, max);
    return sdk_size(sdk_width(field), field_height(node, sdk_width(field)));
}

static void draw_range(SdkNode node, SdkPoint inside, uint32_t width) {
    uint8_t text[range_bytes];
    uint32_t length = range_text(node, text);
    if (!two_lines(node, width)) {
        form_draw_bytes(node, text, length, inside);
        return;
    }
    uint32_t first = form_date_bytes + form_halves;
    uint32_t second = first + 1;
    form_draw_bytes(node, text, form_less(first, length), inside);
    if (length > second) {
        SdkPoint below = sdk_point(sdk_left(inside), sdk_top(inside) + sdk_token(sdk_token_line_height_body));
        form_draw_bytes(node, text + second, length - second, below);
    }
}

static uint32_t grid_hit(SdkNode node, SdkPoint where) {
    if (!opened(node)) {
        return form_hit_none;
    }
    FormDayMarks marks = marks_of(node);
    return form_month_hit(&marks, where);
}

static void paint_pane(SdkNode node, SdkPoint point, SdkSize size) {
    FormDayMarks marks = marks_of(node);
    SdkPoint where = sdk_hover_point(node);
    if (where != sdk_hover_none) {
        form_month_point(node, &marks, form_month_hit(&marks, where));
    }
    form_month_paint(node, point, &marks);
    sdk_focus(node, point, size);
}

static void paint_field(SdkNode node, SdkPoint point, SdkSize size) {
    SdkSize field = sdk_size(sdk_width(size), field_height(node, sdk_width(size)));
    SdkPoint inside = form_field_draw(node, form_date_range_picker_label, point, field);
    uint32_t style = opened(node) ? sdk_style_link : sdk_style_body;
    draw_range(node, inside, sdk_width(size));
    form_calendar_icon(point, sdk_width(size), sdk_top(inside), style);
    sdk_hover_takes(node, 1);
}

static void announce_closed(SdkNode node) {
    uint8_t text[range_bytes];
    sdk_a11y(node, sdk_role_button, form_date_range_picker_label);
    form_scratch_of(text, range_text(node, text));
    sdk_a11y_state(node, sdk_a11y_has_expanded, sdk_ref_scratch);
}

void form_range_paint(SdkNode node, SdkPoint point, SdkSize size) {
    if (form_is_pane(node)) {
        paint_pane(node, point, size);
        return;
    }
    paint_field(node, point, size);
    sdk_focus(node, point, size);
    if (stays_open(node)) {
        SdkPoint panel = sdk_point(sdk_left(point), sdk_top(point) + grid_top(node, sdk_width(size)));
        sdk_overlay_box(node, panel, form_month_size(sdk_width(size)), sdk_box_popup);
        FormDayMarks marks = marks_of(node);
        form_month_a11y(node, &marks, form_date_range_picker_label, sdk_a11y_has_expanded | sdk_a11y_expanded);
        return;
    }
    announce_closed(node);
}

static void pick(SdkNode node, uint32_t serial) {
    FormDayMarks marks = marks_of(node);
    uint32_t slots = form_date_range_picker_start | (uint32_t)form_date_range_picker_end << form_slot_shift;
    if (form_allowed(&marks, serial) && form_range_pick(node, serial, slots, picking_end)) {
        set_open(node, false);
    }
}

static uint32_t part_of(SdkNode node, SdkPoint where) {
    return form_is_pane(node) ? grid_hit(node, where) : field_held;
}

static uint32_t pressed(SdkNode node, SdkPoint where) {
    uint32_t keep = sdk_state(node) & kept;
    uint32_t hit = part_of(node, where);
    if (hit == field_held) {
        sdk_set_state(node, keep | field_held);
    } else if (hit == form_hit_previous || hit == form_hit_next) {
        sdk_set_state(node, keep | (hit == form_hit_previous ? held_previous : held_next));
    } else if (hit != form_hit_none) {
        sdk_set_state(node, (keep & (picking_end | was_focused)) | hit | held_day);
    }
    return 1;
}

static void paged(SdkNode node, uint32_t state) {
    uint32_t serial = form_months_moved(cursor(node), (state & held_previous) != 0 ? -1 : 1);
    sdk_set_state(node, (state & (picking_end | was_focused)) | serial);
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t state = sdk_state(node);
    sdk_set_state(node, state & kept);
    if (inside == 0) {
        return 1;
    }
    if ((state & field_held) != 0) {
        set_open(node, !opened(node));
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
    uint32_t start = form_week_start(node, form_date_range_picker_first_day_of_week);
    return form_month_turn(node, form_cursor_moved(cursor(node), key, start), picking_end | was_focused);
}

static uint32_t word_of(SdkNode node) {
    if (!opened(node)) {
        return 1;
    }
    FormDayMarks marks = marks_of(node);
    return (sdk_state(node) & held_day) != 0 ? 0 : form_month_word(&marks);
}

uint32_t form_range_event(SdkNode node, uint32_t kind, uint32_t argument) {
    switch (kind) {
    case sdk_event_dismiss:
        if (opened(node)) {
            set_open(node, false);
            return !opened(node) ? 1 : 0;
        }
        return 0;
    case sdk_event_part: return part_of(node, argument);
    case sdk_event_parts: return word_of(node);
    case sdk_event_press: return pressed(node, argument);
    case sdk_event_release: return released(node, argument);
    case sdk_event_key: return keyed(node, argument);
    default: return 0;
    }
}
