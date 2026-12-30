#ifndef JUI_PACKAGES_CHART_SRC_CATALOG_H
#define JUI_PACKAGES_CHART_SRC_CATALOG_H

#define chart_catalog_hash 0x2ab093d8u

enum {
    chart_series = 0,
    chart_line_chart = 1,
    chart_bar_chart = 2,
    chart_pie_chart = 3,
    chart_scatter_chart = 4,
    chart_heat_map = 5,
    chart_kpi = 6,
    chart_kind_count = 7
};

enum {
    chart_series_values = 0,
    chart_series_label = 1,
    chart_series_x = 2,
    chart_series_color = 3,
    chart_series_unknown = 4,
    chart_series_unknown_label = 5,
    chart_line_chart_labels = 0,
    chart_line_chart_area = 1,
    chart_line_chart_decimals = 2,
    chart_line_chart_min = 3,
    chart_line_chart_max = 4,
    chart_line_chart_height = 5,
    chart_bar_chart_labels = 0,
    chart_bar_chart_stacked = 1,
    chart_bar_chart_decimals = 2,
    chart_bar_chart_max = 3,
    chart_bar_chart_height = 4,
    chart_pie_chart_values = 0,
    chart_pie_chart_labels = 1,
    chart_pie_chart_donut = 2,
    chart_pie_chart_decimals = 3,
    chart_pie_chart_height = 4,
    chart_pie_chart_unknown = 5,
    chart_pie_chart_unknown_label = 6,
    chart_scatter_chart_decimals = 0,
    chart_scatter_chart_height = 1,
    chart_heat_map_values = 0,
    chart_heat_map_columns = 1,
    chart_heat_map_row_labels = 2,
    chart_heat_map_column_labels = 3,
    chart_heat_map_decimals = 4,
    chart_heat_map_height = 5,
    chart_kpi_value = 0,
    chart_kpi_label = 1,
    chart_kpi_decimals = 2,
    chart_kpi_delta = 3,
    chart_kpi_trend = 4,
    chart_kpi_format = 5,
};

enum {
    chart_series_color_auto = 1,
    chart_series_color_blue = 2,
    chart_series_color_green = 3,
    chart_series_color_gold = 4,
    chart_series_color_red = 5,
    chart_series_color_cyan = 6,
    chart_series_color_purple = 7,
    chart_series_color_magenta = 8,
    chart_series_color_orange = 9,
    chart_kpi_format_plain = 1,
    chart_kpi_format_compact = 2,
    chart_kpi_format_percent = 3,
};

#endif
