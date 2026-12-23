#include "parts.h"

enum {
    digits_largest = 10,
    decimal_base = 10,
    share_limit = 33554431,
    label_limit = 96,
    lead_mask = 192,
    lead_inner = 128,
    scratch_room = 256
};

typedef struct {
    uint32_t used;
    bool open;
} Line;

static void put(Line *line, uint32_t byte) {
    if (line->open) {
        line->used = sdk_scratch_put(byte);
        line->open = line->used != 0;
    }
}

static bool room_for(Line *line, uint32_t length) {
    line->open = line->open && length <= scratch_room - line->used;
    return line->open;
}

static void put_text(Line *line, const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) {
        length++;
    }
    if (room_for(line, length)) {
        for (uint32_t index = 0; index < length; index++) {
            put(line, (uint32_t)text[index]);
        }
    }
}

static uint32_t digit_count(uint32_t number) {
    uint32_t count = 1;
    while (number >= decimal_base) {
        number /= decimal_base;
        count++;
    }
    return count;
}

static void put_digits(Line *line, uint32_t number, uint32_t width) {
    uint32_t digits[digits_largest];
    uint32_t count = 0;
    do {
        digits[count] = '0' + number % decimal_base;
        count++;
        number /= decimal_base;
    } while ((number > 0 || count < width) && count < digits_largest);
    for (uint32_t index = count; index > 0; index--) {
        put(line, digits[index - 1]);
    }
}

static uint32_t unit_of(uint32_t decimals) {
    uint32_t unit = 1;
    for (uint32_t index = 0; index < decimals; index++) {
        unit *= decimal_base;
    }
    return unit;
}

static void put_figure(Line *line, int32_t value, uint32_t decimals, uint32_t suffix) {
    uint32_t unit = unit_of(decimals);
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    uint32_t length = digit_count(magnitude / unit) + (value < 0 ? 1u : 0u) + (unit > 1 ? decimals + 1 : 0) + (suffix != 0 ? 1u : 0u);
    if (!room_for(line, length)) {
        return;
    }
    if (value < 0) {
        put(line, '-');
    }
    put_digits(line, magnitude / unit, 1);
    if (unit > 1) {
        put(line, '.');
        put_digits(line, magnitude % unit, decimals);
    }
    if (suffix != 0) {
        put(line, suffix);
    }
}

static void put_name(Line *line, SdkNode node, uint32_t name) {
    uint32_t byte = sdk_text_byte(node, name, 0);
    for (uint32_t place = 1; byte != sdk_byte_end && (place <= label_limit || (byte & lead_mask) == lead_inner); place++) {
        put(line, byte);
        byte = sdk_text_byte(node, name, place);
    }
}

static void put_label(Line *line, SdkNode node, uint32_t slot, uint32_t index) {
    if (chart_named(node, slot, index)) {
        put_name(line, node, chart_label(slot, index));
    } else {
        put_figure(line, (int32_t)(index + 1), 0, 0);
    }
}

static void put_range(Line *line, int32_t low, int32_t high, uint32_t decimals) {
    put_figure(line, low, decimals, 0);
    if (high != low) {
        put_text(line, " to ");
        put_figure(line, high, decimals, 0);
    }
}

static void expose(SdkNode node, uint32_t role) {
    if (sdk_child_count(node) > 0) {
        sdk_a11y_name_from(node, sdk_child(node, 0), chart_series_label);
    }
    sdk_a11y(node, role, sdk_slot_count);
}

static void list_range(SdkNode node, uint32_t slot, int32_t *low, int32_t *high) {
    uint32_t count = sdk_list_count(node, slot);
    *low = count > 0 ? chart_bounded(sdk_list_value(node, slot, 0)) : 0;
    *high = *low;
    for (uint32_t index = 1; index < count; index++) {
        int32_t value = chart_bounded(sdk_list_value(node, slot, index));
        *low = value < *low ? value : *low;
        *high = value > *high ? value : *high;
    }
}

static void selected_values(SdkNode node, uint32_t chosen, uint32_t decimals) {
    Line line = {0, true};
    put_figure(&line, (int32_t)chosen, 0, 0);
    put_text(&line, ": ");
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        put_text(&line, series > 0 ? ", " : "");
        put_figure(&line, sdk_list_value(sdk_child(node, series), chart_series_values, chosen - 1), decimals, 0);
    }
}

static void series_ranges(SdkNode node, uint32_t decimals) {
    Line line = {0, true};
    for (uint32_t series = 0; series < sdk_child_count(node); series++) {
        int32_t low = 0;
        int32_t high = 0;
        list_range(sdk_child(node, series), chart_series_values, &low, &high);
        put_text(&line, series > 0 ? ", " : "");
        put_range(&line, low, high, decimals);
    }
}

void chart_expose_series(SdkNode node, uint32_t decimals_slot) {
    uint32_t decimals = chart_format(node, decimals_slot);
    uint32_t chosen = chart_selected(node, chart_categories(node));
    expose(node, sdk_role_image);
    sdk_scratch_clear();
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
    sdk_scratch_clear();
    Line line = {0, true};
    for (uint32_t order = 0; order < chart_tip_rows(node); order++) {
        ChartTipRow row = chart_tip_row(node, chosen - 1, order);
        if (row.figure) {
            put_text(&line, order > 1 ? ", " : ": ");
            put_figure(&line, row.value, row.format, 0);
        } else {
            put_name(&line, row.node, row.name);
        }
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

static void heat_value(SdkNode node, uint32_t chosen, uint32_t decimals) {
    Line line = {0, true};
    if (chosen == 0) {
        int32_t low = 0;
        int32_t high = 0;
        list_range(node, chart_heat_map_values, &low, &high);
        put_range(&line, low, high, decimals);
        return;
    }
    uint32_t columns = chart_heat_columns(node);
    put_label(&line, node, chart_heat_map_row_labels, (chosen - 1) / columns);
    put_text(&line, ", ");
    put_label(&line, node, chart_heat_map_column_labels, (chosen - 1) % columns);
    put_text(&line, ": ");
    put_figure(&line, sdk_list_value(node, chart_heat_map_values, chosen - 1), decimals, 0);
}

void chart_expose_heat(SdkNode node, uint32_t chosen) {
    int32_t low = 0;
    int32_t high = 0;
    uint32_t decimals = chart_format(node, chart_heat_map_decimals);
    expose(node, sdk_role_image);
    sdk_scratch_clear();
    heat_value(node, chosen, decimals);
    sdk_a11y_state(node, 0, sdk_ref_scratch);
    list_range(node, chart_heat_map_values, &low, &high);
    sdk_scratch_clear();
    Line line = {0, true};
    put_text(&line, "Colour key: ");
    put_figure(&line, low, decimals, 0);
    put_text(&line, " lightest, ");
    put_figure(&line, high, decimals, 0);
    put_text(&line, " darkest");
    sdk_a11y_description(node, sdk_ref_scratch);
}

static void put_share(Line *line, int32_t value, int32_t total) {
    uint32_t part = value > 0 ? (uint32_t)value : 0;
    uint32_t whole = (uint32_t)total;
    while (whole > share_limit) {
        part >>= 1;
        whole >>= 1;
    }
    put_figure(line, (int32_t)(part * chart_percent / chart_more(whole, 1)), 0, '%');
}

static void selected_slice(Line *line, SdkNode node, uint32_t index, int32_t total) {
    int32_t value = sdk_list_value(node, chart_pie_chart_values, index);
    put_label(line, node, chart_pie_chart_labels, index);
    put_text(line, ": ");
    put_figure(line, value, chart_format(node, chart_pie_chart_decimals), 0);
    put_text(line, ", ");
    put_figure(line, chart_share(value, total), 1, '%');
}

void chart_expose_pie(SdkNode node, uint32_t chosen) {
    int32_t total = chart_pie_total(node);
    uint32_t count = chart_less(sdk_list_count(node, chart_pie_chart_values), chart_mark_cap);
    expose(node, sdk_role_image);
    sdk_scratch_clear();
    Line line = {0, true};
    for (uint32_t index = 0; index < count && total > 0 && chosen == 0; index++) {
        put_text(&line, index > 0 ? ", " : "");
        put_share(&line, chart_bounded(sdk_list_value(node, chart_pie_chart_values, index)), total);
    }
    if (chosen > 0) {
        selected_slice(&line, node, chosen - 1, total);
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

void chart_expose_total(SdkNode node, int32_t total) {
    sdk_scratch_clear();
    Line line = {0, true};
    put_text(&line, "Total: ");
    put_figure(&line, total, chart_format(node, chart_pie_chart_decimals), 0);
    sdk_a11y_description(node, sdk_ref_scratch);
}

void chart_expose_kpi(SdkNode node, uint32_t decimals, int32_t value, int32_t delta) {
    sdk_a11y(node, sdk_role_text, chart_kpi_label);
    sdk_scratch_clear();
    Line line = {0, true};
    put_figure(&line, value, decimals, 0);
    if (delta != 0) {
        put_text(&line, delta > 0 ? " +" : " -");
        put_figure(&line, delta > 0 ? delta : -delta, 1, '%');
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}
