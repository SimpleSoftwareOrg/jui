#include "parts.h"

typedef struct {
    uint64_t identity;
    bool hold;
} Pins;

typedef struct {
    uint32_t widest;
    uint32_t next;
    uint32_t count;
} Givers;

static Pins pins;

static uint32_t asked_pin(SdkNode column) {
    uint32_t pin = (uint32_t)sdk_number(column, table_data_column_pinned);
    bool edge = pin == table_data_column_pinned_start || pin == table_data_column_pinned_end;
    return edge ? pin : table_data_column_pinned_none;
}

void table_weigh_pins(SdkNode grid) {
    uint32_t fixed = table_lead_width(grid) + table_more_width(grid);
    uint32_t widest = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        if (table_column_hidden(grid, i)) {
            continue;
        }
        SdkNode column = sdk_child(grid, i);
        uint32_t width = table_column_width(column);
        bool pinned = asked_pin(column) != table_data_column_pinned_none;
        fixed += pinned ? width : 0;
        widest = pinned ? widest : table_more(widest, width);
    }
    pins = (Pins){sdk_identity(grid), fixed + widest <= table_rows_width(grid, sdk_child_size(grid))};
}

static bool pins_hold(SdkNode grid) {
    if (pins.identity != sdk_identity(grid)) {
        table_weigh_pins(grid);
    }
    return pins.hold;
}

uint32_t table_pin_of(SdkNode column) {
    uint32_t pin = asked_pin(column);
    return pin == table_data_column_pinned_none || pins_hold(sdk_parent(column)) ? pin : table_data_column_pinned_none;
}

uint32_t table_column_width(SdkNode column) {
    uint32_t shared = 0;
    if (table_shared_width(column, &shared)) {
        return shared;
    }
    return sdk_width(table_column_measure(column, 0));
}

uint32_t table_lead_width(SdkNode grid) {
    bool checks = sdk_number(grid, table_data_grid_selection_mode) == table_data_grid_selection_mode_multiple;
    return checks ? table_check_column : 0;
}

uint32_t table_columns_width(SdkNode grid) {
    uint32_t total = table_lead_width(grid);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        if (!table_column_hidden(grid, i)) {
            total += table_column_width(sdk_child(grid, i));
        }
    }
    return total;
}

static uint32_t given(SdkNode column) {
    uint32_t content = table_content_width(column);
    return table_free_column(column) && !table_holds_figures(column) && content == table_column_width(column) ? content : 0;
}

static Givers givers_of(SdkNode grid) {
    Givers givers = {0, 0, 0};
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        uint32_t width = given(sdk_child(grid, i));
        if (width > givers.widest) {
            givers = (Givers){width, givers.widest, 0};
        } else if (width < givers.widest) {
            givers.next = table_more(givers.next, width);
        }
        givers.count += width == givers.widest ? 1 : 0;
    }
    return givers;
}

static void give_up(SdkNode grid, uint32_t missing, Givers givers) {
    uint32_t share = (missing + givers.count - 1) / givers.count;
    uint32_t left = table_more(givers.widest > share ? givers.widest - share : 0, givers.next);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (given(column) == givers.widest) {
            table_widen(column, left);
        }
    }
}

void table_fit_columns(SdkNode grid, uint32_t room) {
    Givers givers = givers_of(grid);
    uint32_t total = table_columns_width(grid);
    while (total > room && givers.widest > 0) {
        give_up(grid, total - room, givers);
        givers = givers_of(grid);
        total = table_columns_width(grid);
    }
}

bool table_free_column(SdkNode column) {
    return sdk_number(column, table_data_column_width) <= 0 && table_resized_width(column) == 0;
}

static uint32_t free_count(SdkNode grid) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        count += table_free_column(sdk_child(grid, i)) ? 1 : 0;
    }
    return count;
}

static void spread_spare(SdkNode grid, uint32_t room) {
    uint32_t total = table_columns_width(grid);
    uint32_t count = free_count(grid);
    if (room >= sdk_pack_mask || total >= room || count == 0) {
        return;
    }
    uint32_t share = (room - total) / count;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        if (table_free_column(column)) {
            table_widen(column, table_column_width(column) + share);
        }
    }
}

static uint32_t content_of(SdkNode grid, SdkNode column) {
    if (!table_free_column(column)) {
        return 0;
    }
    return table_holds_figures(column) ? table_figure_width(grid, column) : table_kept_width(column);
}

void table_measure_columns(SdkNode grid, uint32_t room) {
    if (table_share_columns(grid, room)) {
        table_weigh_pins(grid);
        return;
    }
    table_size_columns(grid);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        SdkNode column = sdk_child(grid, i);
        table_set_content(column, content_of(grid, column));
    }
    table_fit_columns(grid, room);
    spread_spare(grid, room);
    table_weigh_pins(grid);
}

uint32_t table_side_width(SdkNode grid, uint32_t pin) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        if (!table_column_hidden(grid, i)) {
            total += table_pin_of(sdk_child(grid, i)) == pin ? table_column_width(sdk_child(grid, i)) : 0;
        }
    }
    return total;
}

static uint32_t middle_room(SdkNode grid) {
    uint32_t width = table_rows_width(grid, sdk_child_size(grid));
    uint32_t start = table_side_width(grid, table_data_column_pinned_start);
    uint32_t fixed = table_lead_width(grid) + start + table_side_width(grid, table_data_column_pinned_end) + table_more_width(grid);
    return width > fixed ? width - fixed : 0;
}

uint32_t table_middle_width(SdkNode grid, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        if (table_column_hidden(grid, i)) {
            continue;
        }
        SdkNode column = sdk_child(grid, i);
        if (table_pin_of(column) != table_data_column_pinned_none) {
            continue;
        }
        if (seen == index) {
            return table_column_width(column);
        }
        seen++;
    }
    return 0;
}

static uint32_t passed_width(SdkNode grid, uint32_t skip) {
    uint32_t total = 0;
    uint32_t seen = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid) && seen < skip; i++) {
        if (table_column_hidden(grid, i)) {
            continue;
        }
        SdkNode column = sdk_child(grid, i);
        bool middle = table_pin_of(column) == table_data_column_pinned_none;
        total += middle ? table_column_width(column) : 0;
        seen += middle ? 1 : 0;
    }
    return total;
}

uint32_t table_skip_limit(SdkNode grid) {
    uint32_t width = table_rows_width(grid, sdk_child_size(grid));
    uint32_t more = table_more_width(grid);
    if (table_columns_width(grid) <= (width > more ? width - more : 0)) {
        return 0;
    }
    uint32_t room = middle_room(grid);
    uint32_t left = passed_width(grid, sdk_child_count(grid));
    uint32_t skip = 0;
    while (skip < table_skip_cap && left > room && table_middle_width(grid, skip + 1) > 0) {
        left -= table_middle_width(grid, skip);
        skip++;
    }
    return skip;
}

void table_bar_across(SdkNode grid, SdkPoint point, SdkSize size) {
    if (table_skip_limit(grid) == 0) {
        return;
    }
    uint32_t fixed = table_lead_width(grid) + table_side_width(grid, table_data_column_pinned_start);
    SdkRows places = {passed_width(grid, table_column_skip(grid)), middle_room(grid), passed_width(grid, sdk_child_count(grid))};
    sdk_scroll_across(grid, sdk_point(sdk_left(point) + fixed, sdk_top(point)), sdk_size(places.shown, sdk_height(size)), &places);
}

uint32_t table_skip_at(SdkNode grid, uint32_t place) {
    uint32_t limit = table_skip_limit(grid);
    uint32_t skip = 0;
    while (skip < limit && place >= passed_width(grid, skip) + table_middle_width(grid, skip) / table_halves) {
        skip++;
    }
    return place + middle_room(grid) >= passed_width(grid, sdk_child_count(grid)) ? limit : skip;
}

static uint32_t middle_place(SdkNode grid, uint32_t index) {
    uint32_t place = 0;
    for (uint32_t i = 0; i < index; i++) {
        if (!table_column_hidden(grid, i) && table_pin_of(sdk_child(grid, i)) == table_data_column_pinned_none) {
            place++;
        }
    }
    return place;
}

uint32_t table_skip_to(SdkNode grid, uint32_t index) {
    uint32_t skip = table_column_skip(grid);
    if (table_pin_of(sdk_child(grid, index)) != table_data_column_pinned_none) {
        return skip;
    }
    uint32_t place = middle_place(grid, index);
    if (place < skip) {
        return place;
    }
    uint32_t limit = table_skip_limit(grid), room = middle_room(grid);
    uint32_t end = passed_width(grid, place + 1);
    while (skip < place && skip < limit && end - passed_width(grid, skip) > room) {
        skip++;
    }
    return skip;
}
