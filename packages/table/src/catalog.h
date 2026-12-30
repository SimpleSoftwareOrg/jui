#ifndef JUI_PACKAGES_TABLE_SRC_CATALOG_H
#define JUI_PACKAGES_TABLE_SRC_CATALOG_H

#define table_catalog_hash 0xc11a2ddbu

enum {
    table_data_grid = 0,
    table_data_column = 1,
    table_data_pager = 2,
    table_descriptions = 3,
    table_description_item = 4,
    table_statistic = 5,
    table_kind_count = 6
};

enum {
    table_data_grid_rows = 0,
    table_data_grid_row_key = 1,
    table_data_grid_sort = 2,
    table_data_grid_filter = 3,
    table_data_grid_selection = 4,
    table_data_grid_selection_mode = 5,
    table_data_grid_action = 6,
    table_data_grid_select_all_label = 8,
    table_data_grid_empty_text = 9,
    table_data_grid_resize_hint = 10,
    table_data_column_field = 0,
    table_data_column_title = 1,
    table_data_column_type = 2,
    table_data_column_width = 3,
    table_data_column_align = 4,
    table_data_column_pinned = 5,
    table_data_column_currency = 6,
    table_data_column_min_width = 8,
    table_data_column_priority = 9,
    table_data_column_line2 = 10,
    table_data_pager_page = 0,
    table_data_pager_page_size = 1,
    table_data_pager_total = 2,
    table_data_pager_action = 3,
    table_descriptions_title = 0,
    table_descriptions_columns = 1,
    table_descriptions_layout = 2,
    table_descriptions_bordered = 3,
    table_description_item_label = 0,
    table_description_item_span = 1,
    table_statistic_title = 0,
    table_statistic_value = 1,
    table_statistic_precision = 2,
    table_statistic_prefix = 3,
    table_statistic_suffix = 4,
    table_statistic_trend = 5,
    table_statistic_since = 6,
    table_statistic_status = 8,
};

enum {
    table_data_grid_selection_mode_none = 1,
    table_data_grid_selection_mode_single = 2,
    table_data_grid_selection_mode_multiple = 3,
    table_data_column_type_text = 1,
    table_data_column_type_number = 2,
    table_data_column_type_money = 3,
    table_data_column_type_date = 4,
    table_data_column_type_boolean = 5,
    table_data_column_type_enum = 6,
    table_data_column_align_start = 1,
    table_data_column_align_center = 2,
    table_data_column_align_end = 3,
    table_data_column_pinned_none = 1,
    table_data_column_pinned_start = 2,
    table_data_column_pinned_end = 3,
    table_descriptions_layout_horizontal = 1,
    table_descriptions_layout_vertical = 2,
    table_statistic_trend_none = 1,
    table_statistic_trend_up = 2,
    table_statistic_trend_down = 3,
    table_statistic_status_none = 1,
    table_statistic_status_passed = 2,
    table_statistic_status_failed = 3,
};

#endif
