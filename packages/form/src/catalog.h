#ifndef JUI_PACKAGES_FORM_SRC_CATALOG_H
#define JUI_PACKAGES_FORM_SRC_CATALOG_H

#define form_catalog_hash 0xe3323902u

enum {
    form_select = 0,
    form_select_option = 1,
    form_auto_complete = 2,
    form_date_range_picker = 3,
    form_calendar = 4,
    form_money_input = 5,
    form_form = 6,
    form_form_item = 7,
    form_kind_count = 8
};

enum {
    form_select_label = 0,
    form_select_value = 1,
    form_select_mode = 2,
    form_select_placeholder = 3,
    form_select_open = 4,
    form_select_searchable = 5,
    form_select_option_label = 0,
    form_select_option_value = 1,
    form_auto_complete_label = 0,
    form_auto_complete_value = 1,
    form_auto_complete_placeholder = 2,
    form_auto_complete_action = 3,
    form_date_range_picker_label = 0,
    form_date_range_picker_start = 1,
    form_date_range_picker_end = 2,
    form_date_range_picker_min = 3,
    form_date_range_picker_max = 4,
    form_date_range_picker_open = 5,
    form_calendar_value = 0,
    form_calendar_range_end = 1,
    form_calendar_month = 2,
    form_calendar_view = 3,
    form_calendar_mode = 4,
    form_calendar_marked = 5,
    form_calendar_action = 6,
    form_money_input_label = 0,
    form_money_input_value = 1,
    form_money_input_currency = 2,
    form_money_input_locale = 3,
    form_money_input_min = 4,
    form_money_input_max = 5,
    form_money_input_placeholder = 6,
    form_form_layout = 0,
    form_form_label_width = 1,
    form_form_summary = 2,
    form_form_item_label = 0,
    form_form_item_required = 1,
    form_form_item_help = 2,
    form_form_item_error = 3,
};

enum {
    form_select_mode_single = 1,
    form_select_mode_multiple = 2,
    form_calendar_view_month = 1,
    form_calendar_view_week = 2,
    form_calendar_mode_single = 1,
    form_calendar_mode_range = 2,
    form_form_layout_horizontal = 1,
    form_form_layout_vertical = 2,
    form_form_layout_inline = 3,
};

#endif
