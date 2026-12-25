#include "parts.h"

static const SdkComponent table_components[table_kind_count] = {
    [table_data_grid] = {table_grid_constrain, table_grid_measure, table_grid_paint, table_grid_event, sdk_value_scrolls},
    [table_data_column] = {0, table_column_measure, table_column_paint, table_column_event, 0},
    [table_data_pager] = {0, table_pager_measure, table_pager_paint, table_pager_event, sdk_value_wide + sdk_value_slot + table_data_pager_page},
    [table_descriptions] = {0, table_details_measure, table_details_paint, 0, 0},
    [table_description_item] = {0, table_item_measure, table_item_paint, 0, 0},
    [table_statistic] = {0, table_figure_measure, table_figure_paint, 0, 0},
};

enum {
    text_export,
    text_grid,
    text_file_name,
    text_total
};

enum {
    call_total = 1
};

static const char *const table_texts[text_total] = {"exportCsv", "grid", "fileName"};

static uint32_t export_csv(SdkNode node) {
    return table_export_csv(node, text_grid, text_file_name);
}

static const SdkFunction table_calls[call_total] = {{text_export, export_csv}};

const SdkPackage table_descriptor = {.abi_hash = sdk_abi_hash,
                                     .catalog_hash = table_catalog_hash,
                                     .component_count = table_kind_count,
                                     .components = table_components,
                                     .function_count = call_total,
                                     .functions = table_calls,
                                     .text_count = text_total,
                                     .texts = table_texts};

const SdkPackage *table_package(void) {
    return &table_descriptor;
}

uint32_t table_less(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

uint32_t table_more(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

uint32_t table_centered(uint32_t outer, uint32_t inner) {
    return outer > inner ? (outer - inner) / table_halves : 0;
}

uint32_t table_fill(SdkSize max, uint32_t fallback) {
    return sdk_width(max) < sdk_pack_mask ? sdk_width(max) : fallback;
}

void table_hide_from(SdkNode node, uint32_t first) {
    for (uint32_t i = first; i < sdk_child_count(node); i++) {
        sdk_place(sdk_child(node, i), sdk_point(table_hidden, table_hidden), 0);
    }
}

uint32_t table_row_height(void) {
    return sdk_token(sdk_token_control_height);
}

uint32_t table_states(SdkNode node) {
    uint32_t states = sdk_hovered(node) != 0 ? sdk_variant_hover : 0;
    states |= sdk_pressed(node) != 0 ? sdk_variant_pressed : 0;
    return states | (sdk_focus_visible(node) != 0 ? sdk_variant_focused : 0);
}

static uint32_t corner(uint32_t left, uint32_t top) {
    return sdk_path_point(sdk_point(left * sdk_path_unit, top * sdk_path_unit));
}

void table_triangle(SdkPoint centre, SdkSize half, bool upward, uint32_t colour) {
    uint32_t left = sdk_left(centre) > sdk_width(half) ? sdk_left(centre) - sdk_width(half) : 0;
    uint32_t right = sdk_left(centre) + sdk_width(half);
    uint32_t high = sdk_top(centre) > sdk_height(half) ? sdk_top(centre) - sdk_height(half) : 0;
    uint32_t low = sdk_top(centre) + sdk_height(half);
    uint32_t base = upward ? low : high;
    uint32_t tip = upward ? high : low;
    uint32_t first = corner(left, base);
    uint32_t second = first != sdk_path_none ? corner(right, base) : sdk_path_none;
    uint32_t third = second != sdk_path_none ? corner(sdk_left(centre), tip) : sdk_path_none;
    if (third != sdk_path_none) {
        sdk_fill(first, table_triangle_corners, colour);
    }
}

void table_check_box(SdkPoint box, uint32_t check, uint32_t states) {
    uint32_t mark = sdk_token(sdk_token_check_size);
    uint32_t style = check == table_check_on ? sdk_box_check_mark : check == table_check_mixed ? sdk_box_check_mixed : sdk_box_check_off;
    sdk_rect(box, sdk_size(mark, mark), style | states << sdk_variant_shift);
}
