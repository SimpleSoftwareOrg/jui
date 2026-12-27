#include "parts.h"

static bool in_sheet(SdkNode node) {
    return (sdk_state(node) & form_when_sheet_bit) != 0;
}

bool form_when_area_for_event(SdkNode node, SdkSize *area) {
    bool sheet = in_sheet(node);
    *area = sdk_child_size(node);
    if (sheet) {
        uint32_t saved = sdk_word(node, form_when_word_width);
        *area = sdk_size(saved > 0 ? saved : sdk_width(*area), sdk_height(*area));
    }
    return sheet;
}

SdkPoint form_when_adjust_point(const WhenLayout *layout, SdkPoint where) {
    return layout->sheet ? sdk_point(sdk_left(where) + layout->panel_left, sdk_top(where) + layout->panel_top) : where;
}

void form_when_marks_for(SdkNode node, WhenMoment value, const WhenRule *rule, FormDayMarks *marks) {
    uint32_t cursor = form_when_cursor(node, value, rule->least);
    uint32_t chosen = value.valid ? value.serial : 0;
    bool ring = sdk_focus_visible(node) != 0 && (sdk_state(node) & form_when_in_times) == 0;
    *marks = (FormDayMarks){form_month_start(cursor), chosen, chosen, cursor, rule->least.serial, rule->most.serial, sdk_slot_count,
                            ring, false, false, 0, 0, cursor, 0, chosen, chosen};
}

static void marks_in(SdkNode node, WhenMoment value, const WhenRule *rule, FormDayMarks *marks) {
    SdkSize area = 0;
    bool sheet = form_when_area_for_event(node, &area);
    WhenLayout layout;
    form_when_layout(node, area, sheet, &layout);
    form_when_marks_for(node, value, rule, marks);
    marks->column = form_calendar_column(layout.month_width);
}

void form_when_constrain(SdkNode node, SdkSize max) {
    if (max == 0 || form_when_disabled(node) || !form_when_open(node) || sdk_width(max) >= form_when_wide_min) {
        sdk_set_state(node, sdk_state(node) & ~(uint32_t)form_when_sheet_bit);
        return;
    }
    (void)sdk_set_word(node, form_when_word_width, sdk_width(max));
    sdk_set_state(node, sdk_state(node) | form_when_sheet_bit);
    sdk_overlay(node, sdk_overlay_modal);
    sdk_focus_scope(node, 1);
}

SdkSize form_when_measure(SdkNode node, SdkSize max) {
    if (form_when_disabled(node) || !form_when_open(node)) {
        return form_field_measure(node, form_when_input_label, max);
    }
    if (in_sheet(node)) {
        uint32_t saved = sdk_word(node, form_when_word_width);
        return form_field_measure(node, form_when_input_label, sdk_size(saved > 0 ? saved : sdk_width(max), sdk_height(max)));
    }
    WhenLayout layout;
    form_when_layout(node, sdk_size(form_fill(max, sdk_pack_mask), sdk_height(max)), false, &layout);
    return sdk_size(layout.panel_width, layout.panel_top + layout.panel_height);
}

static void write_moment(SdkNode node, uint32_t serial, uint32_t minutes, bool with_time) {
    uint8_t iso[form_when_bytes];
    WhenMoment next = {serial, form_when_short(minutes), with_time, true};
    uint32_t length = form_when_format_iso(next, with_time, iso);
    form_write_text(node, form_when_input_value, iso, length);
    (void)sdk_set_word(node, form_when_word_last, form_when_pack(next));
    (void)sdk_action(node, form_when_input_action);
}

static void pick_day_time(SdkNode node, uint32_t serial, WhenMoment value, const WhenRule *rule) {
    uint32_t preferred = value.valid && value.has_time ? value.minutes : form_when_default_minutes;
    uint32_t minutes = preferred;
    if (!form_when_pick_minutes(serial, preferred, rule, &minutes)) {
        return;
    }
    write_moment(node, serial, minutes, true);
    sdk_set_state(node, (sdk_state(node) & form_when_keep_flags) | serial);
    form_when_set_time_cursor(node, form_when_time_index(minutes, rule->step, rule->extra), form_when_time_unset);
}

static void pick_day(SdkNode node, uint32_t serial) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    WhenRule rule = form_when_rule(node, value);
    if (!form_when_day_allowed(serial, &rule)) {
        return;
    }
    if (!form_when_with_time(node)) {
        write_moment(node, serial, 0, false);
        form_when_set_open(node, false, (WhenMoment){serial, 0, false, true});
        return;
    }
    pick_day_time(node, serial, value, &rule);
}

static void pick_time(SdkNode node, uint32_t index) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    WhenRule rule = form_when_rule(node, value);
    uint32_t serial = form_when_cursor(node, value, rule.least);
    if (index >= form_when_time_count(rule.step, rule.extra)) {
        return;
    }
    uint32_t minutes = form_when_time_at(index, rule.step, rule.extra);
    if (!form_when_moment_allowed(serial, minutes, &rule)) {
        return;
    }
    write_moment(node, serial, minutes, true);
    form_when_set_open(node, false, (WhenMoment){serial, form_when_short(minutes), true, true});
    sdk_focus_move(node);
}

static void step_day(SdkNode node, int32_t delta) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    WhenRule rule = form_when_rule(node, value);
    uint32_t base = form_when_base_serial(node, value, rule.least);
    uint32_t target = value.valid ? (uint32_t)((int32_t)base + delta) : base;
    if (target == 0 || target > form_serial_mask || !form_when_day_allowed(target, &rule)) {
        return;
    }
    bool with_time = form_when_with_time(node);
    uint32_t preferred = value.valid && value.has_time ? value.minutes : form_when_default_minutes;
    uint32_t minutes = 0;
    if (with_time && !form_when_pick_minutes(target, preferred, &rule, &minutes)) {
        return;
    }
    write_moment(node, target, minutes, with_time);
}

static uint32_t current_hit(SdkNode node, SdkPoint where) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    WhenRule rule = form_when_rule(node, value);
    SdkSize area = 0;
    bool sheet = form_when_area_for_event(node, &area);
    WhenLayout layout;
    form_when_layout(node, area, sheet, &layout);
    FormDayMarks marks;
    form_when_marks_for(node, value, &rule, &marks);
    marks.column = form_calendar_column(layout.month_width);
    return form_when_hit(node, &marks, &layout, form_when_adjust_point(&layout, where));
}

static uint32_t pressed(SdkNode node, SdkPoint where) {
    uint32_t keep = sdk_state(node) & form_when_kept;
    uint32_t hit = form_when_open(node) ? current_hit(node, where) : form_when_hit_field;
    if (hit == form_when_hit_field) {
        sdk_set_state(node, keep | form_when_held_field);
    } else if (hit == form_hit_previous || hit == form_hit_next) {
        sdk_set_state(node, keep | (hit == form_hit_previous ? form_when_held_previous : form_when_held_next));
    } else if (hit >= form_when_time_hit_base) {
        form_when_set_kept_time(node, hit - form_when_time_hit_base);
        sdk_set_state(node, keep | form_when_held_time);
    } else if (hit > form_when_hit_field) {
        form_when_set_kept_day(node, hit);
        sdk_set_state(node, keep | form_when_held_day);
    }
    return 1;
}

static void paged(SdkNode node, uint32_t state) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    WhenRule rule = form_when_rule(node, value);
    int32_t delta = (state & form_when_held_previous) != 0 ? -1 : 1;
    uint32_t moved = form_months_moved(form_when_cursor(node, value, rule.least), delta);
    sdk_set_state(node, (state & form_when_keep_flags) | moved);
}

static uint32_t released(SdkNode node, uint32_t inside) {
    uint32_t state = sdk_state(node);
    sdk_set_state(node, state & form_when_kept);
    if (inside == 0) {
        return 1;
    }
    if ((state & form_when_held_field) != 0) {
        form_when_set_open(node, !form_when_open(node), form_when_read(node, form_when_input_value, false));
    } else if ((state & (form_when_held_previous | form_when_held_next)) != 0) {
        paged(node, state);
    } else if ((state & form_when_held_day) != 0) {
        pick_day(node, form_when_kept_day(node));
    } else if ((state & form_when_held_time) != 0) {
        pick_time(node, form_when_kept_time(node));
    }
    return 1;
}

static uint32_t move_time_index(uint32_t key, uint32_t index, uint32_t first, uint32_t last) {
    if (key == sdk_key_home) {
        return first;
    }
    if (key == sdk_key_end) {
        return last;
    }
    if (key == sdk_key_up) {
        return index > first ? index - 1 : first;
    }
    return key == sdk_key_down ? (index < last ? index + 1 : last) : form_when_time_unset;
}

static void reveal_time(SdkNode node, uint32_t index, WhenMoment value, const WhenRule *rule) {
    SdkSize area = 0;
    bool sheet = form_when_area_for_event(node, &area);
    WhenLayout layout;
    form_when_layout(node, area, sheet, &layout);
    uint32_t total = form_when_time_count(rule->step, rule->extra);
    uint32_t scroll = form_when_keep_visible(index, form_when_time_first(node, &layout, rule, value), layout.time_shown, total);
    form_when_set_time_cursor(node, index, scroll);
}

static uint32_t selected_time_index(SdkNode node, WhenMoment value, const WhenRule *rule, uint32_t first) {
    uint32_t index = form_when_time_cursor(node);
    if (index != form_when_time_unset) {
        return index;
    }
    return value.valid && value.has_time ? form_when_time_index(value.minutes, rule->step, rule->extra) : first;
}

static uint32_t key_in_times(SdkNode node, uint32_t key, WhenMoment value, const WhenRule *rule) {
    uint32_t first = 0;
    uint32_t last = 0;
    if (!form_when_time_bounds(form_when_cursor(node, value, rule->least), rule, &first, &last)) {
        return 0;
    }
    uint32_t index = selected_time_index(node, value, rule, first);
    if (key == sdk_key_enter || key == sdk_key_space) {
        pick_time(node, index);
        return 1;
    }
    uint32_t next = move_time_index(key, index, first, last);
    if (next == form_when_time_unset) {
        return 0;
    }
    reveal_time(node, next, value, rule);
    return 1;
}

static uint32_t key_in_month(SdkNode node, uint32_t key, WhenMoment value, const WhenRule *rule) {
    uint32_t cursor = form_when_cursor(node, value, rule->least);
    if (key == sdk_key_enter || key == sdk_key_space) {
        pick_day(node, cursor);
        return 1;
    }
    uint32_t next = form_cursor_moved(cursor, key, 0);
    if (next == 0 || next > form_serial_mask) {
        return 0;
    }
    sdk_set_state(node, (sdk_state(node) & form_when_keep_flags) | next);
    return 1;
}

static uint32_t keyed_open(SdkNode node, uint32_t key) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    if (key == sdk_key_escape) {
        form_when_set_open(node, false, value);
        sdk_focus_move(node);
        return 1;
    }
    bool with_time = form_when_with_time(node);
    if (with_time && (key == sdk_key_tab || key == sdk_key_back_tab)) {
        sdk_set_state(node, sdk_state(node) ^ form_when_in_times);
        return 1;
    }
    WhenRule rule = form_when_rule(node, value);
    bool in_times = with_time && (sdk_state(node) & form_when_in_times) != 0;
    return in_times ? key_in_times(node, key, value, &rule) : key_in_month(node, key, value, &rule);
}

static bool opens_field(uint32_t key) {
    bool alt = (sdk_modifiers() & sdk_modifier_alt) != 0;
    return key == sdk_key_enter || key == sdk_key_space || (alt && (key == sdk_key_up || key == sdk_key_down));
}

static uint32_t keyed(SdkNode node, uint32_t key) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    if (form_when_open(node)) {
        return keyed_open(node, key);
    }
    if (opens_field(key)) {
        form_when_set_open(node, true, value);
        return 1;
    }
    if (key == sdk_key_up || key == sdk_key_down) {
        step_day(node, key == sdk_key_up ? 1 : -1);
        return 1;
    }
    return 0;
}

static uint32_t step_scroll(uint32_t current, uint32_t step, uint32_t limit, bool back) {
    return back ? (current > step ? current - step : 0) : form_less(current + step, limit);
}

static uint32_t scroll_times(SdkNode node, const WhenLayout *layout, uint32_t amount, bool back) {
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    WhenRule rule = form_when_rule(node, value);
    uint32_t total = form_when_time_count(rule.step, rule.extra);
    uint32_t max_first = total > layout->time_shown ? total - layout->time_shown : 0;
    uint32_t step = form_more(amount / layout->time_row_height, 1);
    form_when_set_time_scroll(node, step_scroll(form_when_time_first(node, layout, &rule, value), step, max_first, back));
    return 1;
}

static uint32_t scrolled(SdkNode node, uint32_t argument) {
    if (!form_when_open(node)) {
        return 0;
    }
    SdkSize area = 0;
    bool sheet = form_when_area_for_event(node, &area);
    WhenLayout layout;
    form_when_layout(node, area, sheet, &layout);
    uint32_t amount = argument & sdk_pack_mask;
    bool back = (argument & sdk_scroll_back) != 0;
    if (layout.scrolls) {
        form_when_set_sheet_scroll(node, step_scroll(layout.scroll_offset, amount, layout.content_height - layout.panel_height, back));
        return 1;
    }
    return layout.has_time ? scroll_times(node, &layout, amount, back) : 0;
}

static uint32_t word_of(SdkNode node) {
    if (!form_when_open(node)) {
        return 1;
    }
    if ((sdk_state(node) & (form_when_held_day | form_when_held_time)) != 0) {
        return 0;
    }
    WhenMoment value = form_when_read(node, form_when_input_value, false);
    WhenRule rule = form_when_rule(node, value);
    FormDayMarks marks;
    marks_in(node, value, &rule, &marks);
    return form_month_word(&marks);
}

static uint32_t dispatch_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_part) {
        return form_when_open(node) ? current_hit(node, argument) : form_when_hit_field;
    }
    if (kind == sdk_event_parts) {
        return word_of(node);
    }
    if (kind == sdk_event_press) {
        return pressed(node, argument);
    }
    if (kind == sdk_event_release) {
        return released(node, argument);
    }
    return kind == sdk_event_key ? keyed(node, argument) : 0;
}

uint32_t form_when_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (form_when_disabled(node)) {
        return 0;
    }
    if (kind == sdk_event_dismiss && form_when_open(node)) {
        form_when_set_open(node, false, form_when_read(node, form_when_input_value, false));
        sdk_focus_move(node);
        return 1;
    }
    if (kind == sdk_event_scroll) {
        return scrolled(node, argument);
    }
    if (kind == sdk_event_rows) {
        form_when_set_time_scroll(node, argument);
        return 1;
    }
    return dispatch_event(node, kind, argument);
}
