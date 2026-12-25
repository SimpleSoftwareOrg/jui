#include "parts.h"

typedef struct {
    uint64_t identity;
    bool hold;
} Pins;

static Pins pins;

static uint32_t asked_pin(SdkNode column) {
    uint32_t pin = (uint32_t)sdk_number(column, table_data_column_pinned);
    bool edge = pin == table_data_column_pinned_start || pin == table_data_column_pinned_end;
    return edge ? pin : table_data_column_pinned_none;
}

void table_weigh_pins(SdkNode grid) {
    uint32_t fixed = table_lead_width(grid);
    uint32_t widest = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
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
    return sdk_width(table_column_measure(column, 0));
}

uint32_t table_lead_width(SdkNode grid) {
    bool checks = sdk_number(grid, table_data_grid_selection_mode) == table_data_grid_selection_mode_multiple;
    return checks ? table_check_column : 0;
}

uint32_t table_columns_width(SdkNode grid) {
    uint32_t total = table_lead_width(grid);
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        total += table_column_width(sdk_child(grid, i));
    }
    return total;
}

uint32_t table_side_width(SdkNode grid, uint32_t pin) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
        total += table_pin_of(sdk_child(grid, i)) == pin ? table_column_width(sdk_child(grid, i)) : 0;
    }
    return total;
}

static uint32_t middle_room(SdkNode grid) {
    uint32_t width = table_rows_width(grid, sdk_child_size(grid));
    uint32_t start = table_side_width(grid, table_data_column_pinned_start);
    uint32_t fixed = table_lead_width(grid) + start + table_side_width(grid, table_data_column_pinned_end);
    return width > fixed ? width - fixed : 0;
}

uint32_t table_middle_width(SdkNode grid, uint32_t index) {
    uint32_t seen = 0;
    for (uint32_t i = 0; i < sdk_child_count(grid); i++) {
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
        SdkNode column = sdk_child(grid, i);
        bool middle = table_pin_of(column) == table_data_column_pinned_none;
        total += middle ? table_column_width(column) : 0;
        seen += middle ? 1 : 0;
    }
    return total;
}

uint32_t table_skip_limit(SdkNode grid) {
    if (table_columns_width(grid) <= table_rows_width(grid, sdk_child_size(grid))) {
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
