#include "parts.h"

enum {
    digits_largest = 10,
    decimal_base = 10,
    share_limit = 33554431,
    label_limit = 96,
    lead_mask = 192,
    lead_inner = 128
};

static bool put(uint32_t byte) {
    return sdk_scratch_put(byte) != 0;
}

static bool put_text(const char *text) {
    for (uint32_t index = 0; text[index] != 0; index++) {
        if (!put((uint32_t)text[index])) {
            return false;
        }
    }
    return true;
}

static bool put_digits(uint32_t number, uint32_t width) {
    uint32_t digits[digits_largest];
    uint32_t count = 0;
    do {
        digits[count] = '0' + number % decimal_base;
        count++;
        number /= decimal_base;
    } while ((number > 0 || count < width) && count < digits_largest);
    for (uint32_t index = count; index > 0; index--) {
        if (!put(digits[index - 1])) {
            return false;
        }
    }
    return true;
}

static uint32_t unit_of(uint32_t decimals) {
    uint32_t unit = 1;
    for (uint32_t index = 0; index < decimals; index++) {
        unit *= decimal_base;
    }
    return unit;
}

bool chart_scratch_value(int32_t value, uint32_t decimals) {
    uint32_t unit = unit_of(decimals);
    uint32_t magnitude = value < 0 ? 0u - (uint32_t)value : (uint32_t)value;
    if (value < 0 && !put('-')) {
        return false;
    }
    if (!put_digits(magnitude / unit, 1)) {
        return false;
    }
    if (unit > 1) {
        return put('.') && put_digits(magnitude % unit, decimals);
    }
    return true;
}

static bool put_name(SdkNode node, uint32_t name) {
    uint32_t byte = sdk_text_byte(node, name, 0);
    for (uint32_t place = 1; byte != sdk_byte_end && (place <= label_limit || (byte & lead_mask) == lead_inner); place++) {
        if (!put(byte)) {
            return false;
        }
        byte = sdk_text_byte(node, name, place);
    }
    return true;
}

static bool put_label(SdkNode node, uint32_t slot, uint32_t index) {
    if (chart_named(node, slot, index)) {
        return put_name(node, chart_label(slot, index));
    }
    return put_digits(index + 1, 1);
}

static bool put_range(int32_t low, int32_t high, uint32_t decimals) {
    if (!chart_scratch_value(low, decimals)) {
        return false;
    }
    if (high != low) {
        return put_text(" to ") && chart_scratch_value(high, decimals);
    }
    return true;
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
    bool open = put_digits(chosen, 1) && put_text(": ");
    for (uint32_t series = 0; open && series < sdk_child_count(node); series++) {
        open = put_text(series > 0 ? ", " : "") &&
               chart_scratch_value(sdk_list_value(sdk_child(node, series), chart_series_values, chosen - 1), decimals);
    }
}

static void series_ranges(SdkNode node, uint32_t decimals) {
    bool open = true;
    for (uint32_t series = 0; open && series < sdk_child_count(node); series++) {
        int32_t low = 0;
        int32_t high = 0;
        list_range(sdk_child(node, series), chart_series_values, &low, &high);
        open = put_text(series > 0 ? ", " : "") && put_range(low, high, decimals);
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
    bool open = true;
    for (uint32_t order = 0; open && order < chart_tip_rows(node); order++) {
        ChartTipRow row = chart_tip_row(node, chosen - 1, order);
        if (row.figure) {
            open = put_text(order > 1 ? ", " : ": ") && chart_scratch_value(row.value, row.format);
        } else {
            open = put_name(row.node, row.name);
        }
    }
    sdk_a11y_state(node, 0, sdk_ref_scratch);
}

static bool heat_value(SdkNode node, uint32_t chosen, uint32_t decimals) {
    if (chosen == 0) {
        int32_t low = 0;
        int32_t high = 0;
        list_range(node, chart_heat_map_values, &low, &high);
        return put_range(low, high, decimals);
    }
    uint32_t columns = chart_heat_columns(node);
    bool open = put_label(node, chart_heat_map_row_labels, (chosen - 1) / columns) && put_text(", ");
    open = open && put_label(node, chart_heat_map_column_labels, (chosen - 1) % columns) && put_text(": ");
    return open && chart_scratch_value(sdk_list_value(node, chart_heat_map_values, chosen - 1), decimals);
}

static bool heat_key(int32_t low, int32_t high, uint32_t decimals) {
    bool open = put_text("Colour key: ") && chart_scratch_value(low, decimals);
    return open && put_text(" lightest, ") && chart_scratch_value(high, decimals) && put_text(" darkest");
}

void chart_expose_heat(SdkNode node, uint32_t chosen) {
    int32_t low = 0;
    int32_t high = 0;
    uint32_t decimals = chart_format(node, chart_heat_map_decimals);
    expose(node, sdk_role_image);
    sdk_scratch_clear();
    if (heat_value(node, chosen, decimals)) {
        sdk_a11y_state(node, 0, sdk_ref_scratch);
    }
    list_range(node, chart_heat_map_values, &low, &high);
    sdk_scratch_clear();
    if (heat_key(low, high, decimals)) {
        sdk_a11y_description(node, sdk_ref_scratch);
    }
}

static bool put_share(int32_t value, int32_t total) {
    uint32_t part = value > 0 ? (uint32_t)value : 0;
    uint32_t whole = (uint32_t)total;
    while (whole > share_limit) {
        part >>= 1;
        whole >>= 1;
    }
    return put_digits(part * chart_percent / chart_more(whole, 1), 1) && put('%');
}

static bool selected_slice(SdkNode node, uint32_t index, int32_t total) {
    int32_t value = sdk_list_value(node, chart_pie_chart_values, index);
    bool open = put_label(node, chart_pie_chart_labels, index) && put_text(": ");
    open = open && chart_scratch_value(value, chart_format(node, chart_pie_chart_decimals));
    return open && put_text(", ") && chart_scratch_value(chart_share(value, total), 1) && put('%');
}

static void expose_shares(SdkNode node, uint32_t count, int32_t total) {
    bool open = total > 0;
    for (uint32_t index = 0; open && index < count; index++) {
        open = put_text(index > 0 ? ", " : "") && put_share(chart_bounded(sdk_list_value(node, chart_pie_chart_values, index)), total);
    }
}

void chart_expose_pie(SdkNode node, uint32_t chosen) {
    int32_t total = chart_pie_total(node);
    uint32_t count = chart_less(sdk_list_count(node, chart_pie_chart_values), chart_mark_cap);
    expose(node, sdk_role_image);
    sdk_scratch_clear();
    if (chosen == 0) {
        expose_shares(node, count, total);
        sdk_a11y_state(node, 0, sdk_ref_scratch);
    } else if (selected_slice(node, chosen - 1, total)) {
        sdk_a11y_state(node, 0, sdk_ref_scratch);
    }
}

void chart_expose_total(SdkNode node, int32_t total) {
    sdk_scratch_clear();
    if (put_text("Total: ") && chart_scratch_value(total, chart_format(node, chart_pie_chart_decimals))) {
        sdk_a11y_description(node, sdk_ref_scratch);
    }
}

void chart_expose_kpi(SdkNode node, uint32_t decimals, int32_t value, int32_t delta) {
    sdk_a11y(node, sdk_role_text, chart_kpi_label);
    sdk_scratch_clear();
    bool open = chart_scratch_value(value, decimals);
    if (open && delta != 0) {
        open = put_text(delta > 0 ? " +" : " -") && chart_scratch_value(delta > 0 ? delta : -delta, 1) && put('%');
    }
    if (open) {
        sdk_a11y_state(node, 0, sdk_ref_scratch);
    }
}
