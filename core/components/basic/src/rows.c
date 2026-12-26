#include "parts.h"

enum {
    list_horizontal = 2
};

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t row_least(uint32_t gap) {
    return larger(sdk_token(sdk_token_control_height), sdk_token(sdk_token_line_height_body) + gap + gap);
}

static uint32_t row_height(SdkNode child, uint32_t least, uint32_t gap) {
    uint32_t height = sdk_height(sdk_child_size(child));
    return sdk_kind(child) == jui_basic_button ? larger(least, height) : larger(least, height + gap + gap);
}

bool basic_has_rows(SdkNode node) {
    uint32_t kind = sdk_kind(node);
    if (kind == jui_basic_column) {
        return sdk_number(node, jui_basic_column_rows) != 0;
    }
    return kind == jui_basic_list && sdk_number(node, jui_basic_list_rows) != 0 && sdk_number(node, jui_basic_list_direction) != list_horizontal;
}

SdkSize basic_rows_measure(SdkNode node, SdkSize max) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t line = sdk_token(sdk_token_border_width);
    uint32_t least = row_least(gap);
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t count = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize size = sdk_child_size(child);
        if (size == 0) {
            continue;
        }
        height += row_height(child, least, gap) + (count > 0 ? line : 0);
        width = larger(width, sdk_width(size));
        count++;
    }
    return sdk_size(width < sdk_width(max) ? width : sdk_width(max), height < sdk_height(max) ? height : sdk_height(max));
}

void basic_rows_place(SdkNode node, SdkPoint point, SdkSize size) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t line = sdk_token(sdk_token_border_width);
    uint32_t least = row_least(gap);
    uint32_t cursor = sdk_top(point);
    uint32_t count = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (sdk_child_size(child) == 0) {
            sdk_place(child, sdk_point(sdk_left(point), cursor), 0);
            continue;
        }
        cursor += count > 0 ? line : 0;
        uint32_t height = row_height(child, least, gap);
        sdk_place(child, sdk_point(sdk_left(point), cursor), sdk_size(sdk_width(size), height));
        cursor += height;
        count++;
    }
}
