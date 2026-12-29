#include "parts.h"

enum {
    first_mask = 1048575,
    cursor_shift = 20,
    cursor_mask = 63,
    skip_shift = 26,
    wheel_column = 120,
    near_steps = 256,
    range_steps = 4096,
    header_part = 1,
    header_more = 2,
    pin_end_group = 2
};

uint32_t table_kept_first(SdkNode grid) {
    return sdk_state(grid) & first_mask;
}

uint32_t table_first_row(SdkNode grid) {
    uint32_t first = table_kept_first(grid);
    return first < table_row_count(grid) ? first : 0;
}

uint32_t table_cursor_row(SdkNode grid) {
    uint32_t cursor = table_first_row(grid) + (sdk_state(grid) >> cursor_shift & cursor_mask);
    uint32_t count = table_row_count(grid);
    return cursor < count || count == 0 ? cursor : count - 1;
}

uint32_t table_column_skip(SdkNode grid) {
    return table_less(sdk_state(grid) >> skip_shift, table_skip_limit(grid));
}

static uint32_t view_rows(SdkNode grid) {
    uint32_t head = table_row_height();
    uint32_t line = table_body_height(grid);
    uint32_t height = table_rows_height(grid, sdk_child_size(grid));
    return table_more(height > head ? (height - head) / line : 1, 1);
}

static uint32_t last_first(SdkNode grid) {
    uint32_t count = table_row_count(grid);
    uint32_t view = view_rows(grid);
    return count > view ? count - view : 0;
}

static void pack(SdkNode grid, uint32_t top, uint32_t offset, uint32_t skip) {
    sdk_set_state(grid, table_less(top, first_mask) | offset << cursor_shift | skip << skip_shift);
}

static uint32_t name_at(SdkNode grid, uint32_t row) {
    return row < table_row_count(grid) ? table_row_part(grid, table_data_row(grid, row)) : 0;
}

static uint32_t row_named(SdkNode grid, uint32_t name, uint32_t place, uint32_t steps) {
    uint32_t last = table_part_is_key(name) ? steps : 0;
    for (uint32_t step = 0; step <= last; step++) {
        if (step <= place && name_at(grid, place - step) == name) {
            return place - step;
        }
        if (name_at(grid, place + step) == name) {
            return place + step;
        }
    }
    return table_row_count(grid);
}

static void name_cursor(SdkNode grid) {
    sdk_set_mark(grid, name_at(grid, table_cursor_row(grid)));
}

static void keep(SdkNode grid, uint32_t first, uint32_t cursor) {
    uint32_t top = table_less(table_less(first, last_first(grid)), first_mask);
    uint32_t offset = cursor > top ? table_less(cursor - top, cursor_mask) : 0;
    pack(grid, top, offset, table_column_skip(grid));
    name_cursor(grid);
}

static uint32_t followed_top(SdkNode grid, uint32_t place, uint32_t row) {
    uint32_t top = sdk_state(grid) & first_mask;
    if (top > 0 || sdk_held(grid) != 0) {
        return row - table_less(place - top, row);
    }
    uint32_t view = view_rows(grid);
    return sdk_focus_visible(grid) != 0 && row >= view ? row - table_less(view - 1, cursor_mask) : 0;
}

static void follow(SdkNode grid, uint32_t place) {
    uint32_t row = row_named(grid, sdk_mark(grid), place, near_steps);
    bool found = row < table_row_count(grid);
    uint32_t top = found ? followed_top(grid, place, row) : sdk_state(grid) & first_mask;
    uint32_t offset = (found ? row : place) - top;
    bool lost = found ? offset > cursor_mask : top == 0 && offset >= view_rows(grid);
    if (found || lost) {
        pack(grid, top, lost ? 0 : offset, table_column_skip(grid));
    }
    sdk_set_mark(grid, lost ? 0 : name_at(grid, table_cursor_row(grid)));
}

void table_follow_rows(SdkNode grid) {
    bool used = sdk_mark(grid) != 0 || sdk_held(grid) != 0 || sdk_focus_visible(grid) != 0;
    if (table_row_count(grid) == 0 || !used || table_followed(grid)) {
        return;
    }
    follow(grid, (sdk_state(grid) & first_mask) + (sdk_state(grid) >> cursor_shift & cursor_mask));
    table_note_followed(grid);
}

static void move_cursor(SdkNode grid, uint32_t cursor) {
    uint32_t count = table_row_count(grid);
    uint32_t row = count > 0 ? table_less(cursor, count - 1) : 0;
    uint32_t first = table_first_row(grid);
    uint32_t view = view_rows(grid);
    if (row < first) {
        first = row;
    } else if (row >= first + view) {
        first = row + 1 - view;
    }
    keep(grid, first, row);
}

static uint32_t stepped(uint32_t row, uint32_t step, bool back) {
    if (back) {
        return row > step ? row - step : 0;
    }
    return row + step;
}

static uint32_t key_step(SdkNode grid, uint32_t key) {
    switch (key) {
    case sdk_key_up:
    case sdk_key_down: return 1;
    case sdk_key_home:
    case sdk_key_end: return table_row_count(grid);
    default: return 0;
    }
}

static bool key_target(SdkNode grid, uint32_t key, uint32_t *target) {
    uint32_t step = key_step(grid, key);
    bool back = key == sdk_key_up || key == sdk_key_home;
    *target = stepped(table_cursor_row(grid), step, back);
    return step > 0;
}

static uint32_t slid(SdkNode grid, uint32_t steps, bool back) {
    uint32_t before = sdk_state(grid);
    uint32_t skip = table_less(stepped(table_column_skip(grid), steps, back), table_skip_limit(grid));
    uint32_t top = table_first_row(grid);
    pack(grid, top, table_cursor_row(grid) - top, skip);
    return sdk_state(grid) != before ? 1 : 0;
}

static uint32_t panned(SdkNode grid, uint32_t argument) {
    bool back = (argument & sdk_scroll_back) != 0;
    uint32_t skip = table_column_skip(grid);
    bool room = back ? skip > 0 : skip < table_skip_limit(grid);
    uint32_t width = room ? table_middle_width(grid, back ? skip - 1 : skip) : 0;
    if (width == 0 || (argument & sdk_pack_mask) * table_halves < width) {
        return 0;
    }
    return slid(grid, 1, back) != 0 ? width : 0;
}

static uint32_t shown_across(SdkNode grid, uint32_t place) {
    uint32_t top = table_first_row(grid);
    pack(grid, top, table_cursor_row(grid) - top, table_skip_at(grid, place));
    return 1;
}

static uint32_t shown_from(SdkNode grid, uint32_t first) {
    uint32_t before = sdk_state(grid);
    keep(grid, first, table_cursor_row(grid));
    return sdk_state(grid) != before ? 1 : 0;
}

static uint32_t scrolled(SdkNode grid, uint32_t argument) {
    if ((argument & sdk_scroll_pan) != 0) {
        return panned(grid, argument);
    }
    if (table_shift_held() || (argument & sdk_scroll_sideways) != 0) {
        return slid(grid, table_more((argument & sdk_pack_mask) / wheel_column, 1), (argument & sdk_scroll_back) != 0);
    }
    uint32_t steps = table_more((argument & sdk_pack_mask) / table_body_height(grid), 1);
    uint32_t first = stepped(table_first_row(grid), steps, (argument & sdk_scroll_back) != 0);
    return shown_from(grid, first);
}

static uint32_t mode_of(SdkNode grid) {
    return (uint32_t)sdk_number(grid, table_data_grid_selection_mode);
}

static bool multiple(SdkNode grid) {
    return mode_of(grid) == table_data_grid_selection_mode_multiple;
}

static bool chosen(SdkNode grid, bool toggles) {
    uint32_t row = table_data_row(grid, table_cursor_row(grid));
    bool known = table_row_known(grid, row);
    if (known) {
        table_select(grid, row, toggles);
    }
    return known;
}

static uint32_t select_cursor(SdkNode grid) {
    uint32_t mode = mode_of(grid);
    if (table_row_count(grid) == 0 || (mode != table_data_grid_selection_mode_single && mode != table_data_grid_selection_mode_multiple)) {
        return 0;
    }
    uint32_t cursor = table_cursor_row(grid);
    uint32_t start = row_named(grid, sdk_anchor(grid), cursor, range_steps);
    if (multiple(grid) && table_shift_held() && start < table_row_count(grid)) {
        table_select_range(grid, start, cursor);
        return 1;
    }
    if (chosen(grid, multiple(grid))) {
        sdk_set_anchor(grid, name_at(grid, cursor));
    }
    return 1;
}

static uint32_t select_all(SdkNode grid) {
    uint32_t count = multiple(grid) ? table_row_count(grid) : 0;
    if (count > 0) {
        table_select_every(grid, true);
    }
    return count > 0 ? 1 : 0;
}

static uint32_t toggle_all(SdkNode grid) {
    table_select_every(grid, table_select_state(grid) != table_check_on);
    return 1;
}

static uint32_t row_at(SdkNode grid, SdkPoint point) {
    uint32_t head = table_row_height();
    uint32_t line = table_body_height(grid);
    return table_less(table_first_row(grid) + (sdk_top(point) - head) / line, table_row_count(grid));
}

static uint32_t part_of(SdkNode grid, SdkPoint point) {
    return sdk_top(point) < table_row_height() ? header_part : name_at(grid, row_at(grid, point));
}

static bool on_box(SdkNode grid, SdkPoint point) {
    return sdk_left(point) < table_lead_width(grid);
}

static uint32_t hold_box(SdkNode grid, SdkPoint point) {
    sdk_set_anchor(sdk_child(grid, 0), on_box(grid, point) ? 1 : 0);
    return 1;
}

static bool to_pressed_row(SdkNode grid, uint32_t place) {
    uint32_t row = row_named(grid, sdk_pressed_part(), place, near_steps);
    bool found = row < table_row_count(grid);
    if (found) {
        move_cursor(grid, row);
    }
    return found;
}

static uint32_t pressed(SdkNode grid, SdkPoint point) {
    if (sdk_top(point) < table_row_height()) {
        if (table_on_more(grid, point)) {
            sdk_set_anchor(sdk_child(grid, 0), header_more);
            return 1;
        }
        return hold_box(grid, point);
    }
    (void)to_pressed_row(grid, row_at(grid, point));
    return hold_box(grid, point);
}

static uint32_t header_released(SdkNode grid, uint32_t held, SdkPoint lift, bool box) {
    if (held == header_more && table_on_more(grid, lift)) {
        table_toggle_expanded(grid);
        return 1;
    }
    return box ? toggle_all(grid) : 0;
}

static uint32_t released(SdkNode grid, SdkPoint lift) {
    uint32_t held = sdk_anchor(sdk_child(grid, 0));
    bool box = held == 1 && on_box(grid, lift);
    if (lift == 0) {
        return 0;
    }
    if (sdk_pressed_part() == header_part) {
        return header_released(grid, held, lift, box);
    }
    bool picks = box || table_shift_held() || !multiple(grid);
    return picks && to_pressed_row(grid, table_cursor_row(grid)) ? select_cursor(grid) : 0;
}

static uint32_t paged(SdkNode grid, bool back) {
    uint32_t before = sdk_state(grid);
    uint32_t view = view_rows(grid);
    if (last_first(grid) == 0) {
        return 0;
    }
    if (sdk_focused(grid) != 0) {
        move_cursor(grid, stepped(table_cursor_row(grid), view, back));
    } else {
        keep(grid, stepped(table_first_row(grid), view, back), table_cursor_row(grid));
    }
    return sdk_state(grid) != before ? 1 : 0;
}

static uint32_t column_place(SdkNode grid, uint32_t index) {
    uint32_t pin = table_pin_of(sdk_child(grid, index));
    uint32_t group = pin == table_data_column_pinned_start ? 0 : (pin == table_data_column_pinned_end ? pin_end_group : 1);
    return group * sdk_child_count(grid) + index;
}

static uint32_t focused_column(SdkNode grid) {
    uint32_t count = sdk_child_count(grid);
    for (uint32_t i = 0; i < count; i++) {
        if (!table_column_hidden(grid, i) && sdk_focused(sdk_child(grid, i)) != 0) {
            return i;
        }
    }
    return count;
}

static uint32_t to_column(SdkNode grid, uint32_t current, bool back) {
    uint32_t count = sdk_child_count(grid), here = column_place(grid, current);
    uint32_t target = count, best = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t place = column_place(grid, i);
        bool after = back ? place < here : place > here;
        bool closer = target == count || (back ? place > best : place < best);
        if (!table_column_hidden(grid, i) && after && closer) {
            target = i;
            best = place;
        }
    }
    if (target == count) {
        return 0;
    }
    uint32_t top = table_first_row(grid);
    pack(grid, top, table_cursor_row(grid) - top, table_skip_to(grid, target));
    sdk_focus_move(sdk_child(grid, target));
    return 1;
}

static uint32_t side_key(SdkNode grid, uint32_t key) {
    uint32_t focused = focused_column(grid);
    if (focused < sdk_child_count(grid) && to_column(grid, focused, key == sdk_key_left) != 0) {
        return 1;
    }
    if (key == sdk_key_right && table_more_width(grid) > 0) {
        table_toggle_expanded(grid);
        return 1;
    }
    return slid(grid, 1, key == sdk_key_left);
}

static uint32_t row_key(SdkNode grid, uint32_t key) {
    uint32_t target = 0;
    if (!key_target(grid, key, &target)) {
        return 0;
    }
    bool header = focused_column(grid) < sdk_child_count(grid);
    if (header && key == sdk_key_up) {
        return 0;
    }
    move_cursor(grid, target);
    if (header) {
        sdk_focus_move(grid);
    }
    return 1;
}

static uint32_t key_pressed(SdkNode grid, uint32_t key) {
    if (key == sdk_key_page_up || key == sdk_key_page_down) {
        return paged(grid, key == sdk_key_page_up);
    }
    if (key == sdk_key_space) {
        return select_cursor(grid);
    }
    if (key == sdk_key_select_all) {
        return select_all(grid);
    }
    if (key == sdk_key_left || key == sdk_key_right) {
        return side_key(grid, key);
    }
    return row_key(grid, key);
}

static uint32_t noted(SdkNode grid, SdkPoint point) {
    uint32_t handled = pressed(grid, point);
    bool cell = sdk_pressed_part() != 0 && sdk_pressed_part() == name_at(grid, table_cursor_row(grid));
    table_note_pressed(grid, cell ? sdk_left(point) : table_hidden);
    return handled;
}

static uint32_t picked(SdkNode grid) {
    if (table_row_count(grid) == 0) {
        return 0;
    }
    if (mode_of(grid) == table_data_grid_selection_mode_single && !chosen(grid, false)) {
        return 1;
    }
    (void)sdk_action(grid, table_data_grid_action);
    return 1;
}

static bool needs_shares(uint32_t kind) {
    return kind == sdk_event_scroll || kind == sdk_event_rows || kind == sdk_event_across
        || kind == sdk_event_press || kind == sdk_event_release || kind == sdk_event_key;
}

uint32_t table_grid_event(SdkNode node, uint32_t kind, uint32_t argument) {
    table_follow_rows(node);
    if (needs_shares(kind)) {
        (void)table_share_columns(node, table_rows_width(node, sdk_child_size(node)));
    }

    switch (kind) {
    case sdk_event_scroll: return scrolled(node, argument);
    case sdk_event_rows: return shown_from(node, argument);
    case sdk_event_across: return shown_across(node, argument);
    case sdk_event_press: return noted(node, argument);
    case sdk_event_part: return part_of(node, argument);
    case sdk_event_release: return released(node, argument);
    case sdk_event_key: return argument == sdk_key_enter ? picked(node) : key_pressed(node, argument);
    default: return 0;
    }
}
