#include "parts.h"

enum {
    default_page_size = 10,
    pager_width = 320,
    pager_thirds = 3,
    icon_back = 2,
    icon_forward = 3
};

static uint32_t page_size(SdkNode node) {
    int32_t size = sdk_number(node, table_data_pager_page_size);
    return size > 0 ? (uint32_t)size : default_page_size;
}

static uint32_t page_count(SdkNode node) {
    int32_t total = sdk_number(node, table_data_pager_total);
    uint32_t rows = total > 0 ? (uint32_t)total : 0;
    return table_more((rows + page_size(node) - 1) / page_size(node), 1);
}

static uint32_t current_page(SdkNode node) {
    int32_t page = sdk_number(node, table_data_pager_page);
    return table_less(page > 0 ? (uint32_t)page : 0, page_count(node) - 1);
}

SdkSize table_pager_measure(SdkNode node, SdkSize max) {
    (void)node;
    return sdk_size(table_fill(max, pager_width), table_row_height());
}

static void paint_label(SdkNode node, SdkPoint point, SdkSize size) {
    uint8_t text[table_fixed_bytes * table_halves];
    uint32_t used = table_format_fixed(current_page(node) + 1, 0, text, table_fixed_bytes);
    text[used] = '/';
    used++;
    used += table_format_fixed(page_count(node), 0, text + used, table_fixed_bytes);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    SdkPoint middle = sdk_point(sdk_left(point) + sdk_width(size) / pager_thirds, sdk_top(point) + table_centered(sdk_height(size), line));
    table_draw_digits(node, text, used, middle);
}

void table_pager_paint(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t icon = sdk_token(sdk_token_icon_size);
    uint32_t top = sdk_top(point) + table_centered(sdk_height(size), icon);
    uint32_t right = sdk_left(point) + sdk_width(size);
    uint32_t state = sdk_focused(node) != 0 ? sdk_variant_focused : 0;
    sdk_rect(point, size, sdk_box_button_borderless | state << sdk_variant_shift);
    uint32_t back = current_page(node) > 0 ? sdk_style_body : sdk_style_placeholder;
    uint32_t forward = current_page(node) + 1 < page_count(node) ? sdk_style_body : sdk_style_placeholder;
    sdk_icon(sdk_point(sdk_left(point), top), sdk_size(icon, icon), icon_back, back);
    sdk_icon(sdk_point(right > icon ? right - icon : right, top), sdk_size(icon, icon), icon_forward, forward);
    paint_label(node, point, size);
    sdk_focus(node, point, size);
    sdk_a11y(node, sdk_role_group, sdk_slot_count);
}

static uint32_t turn(SdkNode node, bool forward) {
    uint32_t page = current_page(node);
    uint32_t next = forward ? table_less(page + 1, page_count(node) - 1) : (page > 0 ? page - 1 : 0);
    if (next == page) {
        return 1;
    }
    sdk_write_number(node, table_data_pager_page, (int32_t)next);
    sdk_action(node, table_data_pager_action);
    return 1;
}

uint32_t table_pager_event(SdkNode node, uint32_t kind, uint32_t argument) {
    if (kind == sdk_event_key && (argument == sdk_key_left || argument == sdk_key_right)) {
        return turn(node, argument == sdk_key_right);
    }
    if (kind != sdk_event_press) {
        return 0;
    }
    uint32_t third = sdk_width(sdk_child_size(node)) / pager_thirds;
    if (sdk_left(argument) < third || sdk_left(argument) >= third * table_halves) {
        return turn(node, sdk_left(argument) >= third * table_halves);
    }
    return 1;
}
