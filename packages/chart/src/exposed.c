#include "parts.h"

enum {
    digits_largest = 20,
    decimal_base = 10,
    label_limit = 96,
    lead_mask = 192,
    lead_inner = 128,
    scratch_room = 256,
    kpi_label_most = 200,
    places_told = 3
};

typedef struct {
    uint32_t used;
    bool open;
} Line;

static Line line;

static void clear(void) {
    sdk_scratch_clear();
    line = (Line){0, true};
}

static void put(uint32_t byte) {
    if (line.open) {
        line.used = sdk_scratch_put(byte);
        line.open = line.used != 0;
    }
}

static bool room_for(uint32_t length) {
    line.open = line.open && length <= scratch_room - line.used;
    return line.open;
}

static void put_text(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    if (room_for(length)) {
        for (uint32_t index = 0; index < length; index++) {
            put((uint32_t)text[index]);
        }
    }
}

static uint32_t digit_count(uint64_t number) {
    uint32_t count = 1;
    while (number >= decimal_base) {
        number /= decimal_base;
        count++;
    }
    return count;
}

static void put_digits(uint64_t number, uint32_t width) {
    uint8_t digits[digits_largest];
    uint32_t count = 0;
    do {
        digits[count] = ('0' + number % decimal_base) & UINT8_MAX;
        count++;
        number /= decimal_base;
    } while ((number > 0 || count < width) && count < digits_largest);
    for (uint32_t index = count; index > 0; index--) {
        put(digits[index - 1]);
    }
}

static uint64_t unit_of(uint32_t decimals) {
    uint64_t unit = 1;
    for (uint32_t index = 0; index < decimals; index++) {
        unit *= decimal_base;
    }
    return unit;
}

static void put_figure(int64_t value, uint32_t decimals, uint32_t suffix) {
    uint64_t unit = unit_of(decimals);
    uint64_t magnitude = value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
    uint32_t length = digit_count(magnitude / unit) + (value < 0 ? 1u : 0u) + (unit > 1 ? decimals + 1 : 0) + (suffix != 0 ? 1u : 0u);
    if (!room_for(length)) {
        return;
    }
    if (value < 0) {
        put('-');
    }
    put_digits(magnitude / unit, 1);
    if (unit > 1) {
        put('.');
        put_digits(magnitude % unit, decimals);
    }
    if (suffix != 0) {
        put(suffix);
    }
}

static uint32_t name_length(SdkNode node, uint32_t name) {
    uint32_t length = 0;
    uint32_t byte = sdk_text_byte(node, name, 0);
    while (byte != sdk_byte_end && (length < label_limit || (byte & lead_mask) == lead_inner)) {
        length++;
        byte = sdk_text_byte(node, name, length);
    }
    return length;
}

static void put_name(SdkNode node, uint32_t name) {
    uint32_t length = name_length(node, name);
    if (room_for(length)) {
        for (uint32_t place = 0; place < length; place++) {
            put(sdk_text_byte(node, name, place));
        }
    }
}

static void put_label(SdkNode node, uint32_t slot, uint32_t index) {
    if (chart_named(node, slot, index)) {
        put_name(node, chart_label(slot, index));
    } else {
        put_figure((int32_t)(index + 1), 0, 0);
    }
}

static void put_words(SdkNode node) {
    uint32_t slot = chart_unknown_slot(node);
    if (slot < sdk_slot_count) {
        put_name(node, slot);
    } else {
        put_text(chart_unknown_plain);
    }
}

static void put_item(SdkNode node, uint32_t slot, uint32_t index, uint32_t decimals) {
    if (chart_unknown(node, index)) {
        put_words(node);
        return;
    }
    put_name(node, sdk_figure(node, slot, index + 1, decimals));
}

static void put_range(SdkNode node, uint32_t slot, uint32_t decimals) {
    ChartEnds ends = chart_ends(node, slot);
    put_item(node, slot, ends.low, decimals);
    if (ends.high != ends.low) {
        put_text(" to ");
        put_item(node, slot, ends.high, decimals);
    }
}

static void expose(SdkNode node, uint32_t role) {
    if (sdk_child_count(node) > 0) {
        sdk_a11y_name_from(node, sdk_child(node, 0), chart_series_label);
    }
    sdk_a11y(node, role, sdk_slot_count);
}

static void put_series(SdkNode node, uint32_t series) {
    put_text(series > 0 ? ", " : "");
    SdkNode child = sdk_child(node, series);
    if (sdk_child_count(node) > 1 && sdk_text_byte(child, chart_series_label, 0) != sdk_byte_end) {
        put_name(child, chart_series_label);
        put_text(" ");
    }
}

static void selected_values(SdkNode node, uint32_t chosen, uint32_t decimals) {
    put_label(node, chart_frame_of(node, 0, 0).labels, chosen - 1);
    put_text(": ");
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        put_series(node, series);
        put_item(sdk_child(node, series), chart_series_values, chosen - 1, decimals);
    }
}

static uint32_t next_unknown(SdkNode child, uint32_t from) {
    uint32_t count = sdk_list_count(child, chart_series_values);
    uint32_t index = from;
    while (index < count && !chart_unknown(child, index)) {
        index++;
    }
    return index;
}

static void put_places(SdkNode node, uint32_t series) {
    SdkNode child = sdk_child(node, series);
    uint32_t count = sdk_list_count(child, chart_series_values);
    uint32_t index = next_unknown(child, 0);
    if (index >= count || chart_unknown(child, chart_ends(child, chart_series_values).low)) {
        return;
    }
    put_text(", ");
    put_words(child);
    for (uint32_t told = 0; told < places_told && index < count; told++) {
        put_text(told > 0 ? ", " : ": ");
        put_label(node, chart_frame_of(node, 0, 0).labels, index);
        index = next_unknown(child, index + 1);
    }
    put_text(index < count ? ", ..." : "");
}

static void series_ranges(SdkNode node, uint32_t decimals) {
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        put_series(node, series);
        put_range(sdk_child(node, series), chart_series_values, decimals);
        put_places(node, series);
    }
}

void chart_expose_series(SdkNode node, uint32_t decimals_slot) {
    uint32_t decimals = chart_format(node, decimals_slot);
    uint32_t chosen = chart_selected(node, chart_categories(node));
    expose(node, sdk_role_image);
    clear();
    if (chosen > 0) {
        selected_values(node, chosen, decimals);
    } else {
        series_ranges(node, decimals);
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

void chart_expose_scatter(SdkNode node, uint32_t chosen) {
    if (chosen == 0) {
        chart_expose_series(node, chart_scatter_chart_decimals);
        return;
    }
    expose(node, sdk_role_image);
    clear();
    for (uint32_t order = 0; order < chart_tip_rows(node); order++) {
        ChartTipRow row = chart_tip_row(node, chosen - 1, order);
        if (row.item != 0) {
            put_text(order > 1 ? ", " : ": ");
            put_name(row.node, chart_row_figure(&row));
        } else {
            put_name(row.node, row.name);
        }
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

static void heat_value(SdkNode node, uint32_t chosen, uint32_t decimals) {
    if (chosen == 0) {
        put_range(node, chart_heat_map_values, decimals);
        return;
    }
    uint32_t columns = chart_heat_columns(node);
    put_label(node, chart_heat_map_row_labels, (chosen - 1) / columns);
    put_text(", ");
    put_label(node, chart_heat_map_column_labels, (chosen - 1) % columns);
    put_text(": ");
    put_item(node, chart_heat_map_values, chosen - 1, decimals);
}

void chart_expose_heat(SdkNode node, uint32_t chosen) {
    uint32_t decimals = chart_format(node, chart_heat_map_decimals);
    ChartEnds ends = chart_ends(node, chart_heat_map_values);
    expose(node, sdk_role_image);
    clear();
    heat_value(node, chosen, decimals);
    sdk_a11y_state(node, 0, sdk_ref_scratch);
    clear();
    put_text("Colour key: ");
    put_item(node, chart_heat_map_values, ends.low, decimals);
    put_text(" lightest, ");
    put_item(node, chart_heat_map_values, ends.high, decimals);
    put_text(" darkest");
    sdk_a11y_description(node, sdk_ref_scratch);
}

static void put_share(int64_t value, int64_t total) {
    put_figure(chart_share(value, total) / decimal_base, 0, '%');
}

static void selected_slice(SdkNode node, uint32_t index, int64_t total) {
    int64_t value = sdk_list_wide(node, chart_pie_chart_values, index);
    put_label(node, chart_pie_chart_labels, index);
    put_text(": ");
    put_item(node, chart_pie_chart_values, index, chart_format(node, chart_pie_chart_decimals));
    if (chart_unknown_parts(node) == 0) {
        put_text(", ");
        put_figure(chart_share(value, total), 1, '%');
    }
}

static void slice_share(SdkNode node, uint32_t index, int64_t total) {
    if (chart_unknown(node, index)) {
        put_label(node, chart_pie_chart_labels, index);
        put_text(" ");
        put_words(node);
    } else if (chart_unknown_parts(node) > 0) {
        selected_slice(node, index, total);
    } else {
        put_share(sdk_list_wide(node, chart_pie_chart_values, index), total);
    }
}

void chart_expose_pie(SdkNode node, uint32_t chosen) {
    int64_t total = chart_pie_total(node);
    uint32_t count = chart_less(sdk_list_count(node, chart_pie_chart_values), chart_mark_cap);
    expose(node, sdk_role_image);
    clear();
    for (uint32_t index = 0; index < count && (total > 0 || chart_unknown(node, index)) && chosen == 0; index++) {
        put_text(index > 0 ? ", " : "");
        slice_share(node, index, total);
    }
    if (chosen > 0) {
        selected_slice(node, chosen - 1, total);
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

void chart_expose_total(SdkNode node, int64_t total) {
    clear();
    put_text("Total: ");
    put_figure(total, chart_format(node, chart_pie_chart_decimals), 0);
    if (chart_unknown_parts(node) > 0) {
        put_text(chart_unknown_slot(node) < sdk_slot_count ? ", and a part: " : ", and a part that is ");
        put_words(node);
    }
    sdk_a11y_description(node, sdk_ref_scratch);
}

static void put_kpi(SdkNode node) {
    int32_t change = sdk_number(node, chart_kpi_delta);
    put_name(node, sdk_figure(node, chart_kpi_value, 0, chart_kpi_exact(node)));
    if (chart_kpi_compared(node)) {
        put_text(change > 0 ? " +" : (change < 0 ? " -" : " "));
        put_name(node, chart_kpi_change(node));
    }
}

void chart_expose_kpi(SdkNode node) {
    uint32_t length = sdk_text_copy(node, chart_kpi_label, 0);
    clear();
    if (length > kpi_label_most) {
        put_kpi(node);
        sdk_a11y(node, sdk_role_text, chart_kpi_label);
        sdk_a11y_state(node, 0, sdk_ref_scratch);
        return;
    }
    for (uint32_t place = 0; place < length; place++) {
        put(sdk_text_byte(node, chart_kpi_label, place));
    }
    put_text(length > 0 ? ", " : "");
    put_kpi(node);
    sdk_a11y(node, sdk_role_text, sdk_ref_scratch);
}
