#include "parts.h"

enum {
    list_horizontal = 2
};

typedef struct {
    uint32_t gap;
    uint32_t line;
    uint32_t least;
    uint32_t width;
    uint32_t cursor;
    uint32_t between;
    bool place;
} Rows;

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static void row_step(Rows *rows, SdkNode child, uint32_t left, uint32_t width) {
    SdkSize own = sdk_child_size(child);
    if (own == 0) {
        return;
    }
    uint32_t height = larger(rows->least, sdk_height(own) + (sdk_kind(child) == jui_basic_button ? 0 : rows->gap + rows->gap));
    rows->cursor += rows->between;
    if (rows->place) {
        sdk_place(child, sdk_point(left, rows->cursor), sdk_size(width, height));
    }
    rows->cursor += height;
    rows->between = rows->line;
    rows->width = larger(rows->width, sdk_width(own));
}

bool basic_has_rows(SdkNode node) {
    uint32_t kind = sdk_kind(node);
    bool vertical = kind == jui_basic_column || (kind == jui_basic_list && sdk_number(node, jui_basic_list_direction) != list_horizontal);
    return vertical && sdk_number(node, jui_basic_column_rows) != 0;
}

SdkSize basic_rows_walk(SdkNode node, SdkPoint point, SdkSize size, bool place) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t least = larger(sdk_token(sdk_token_control_height), sdk_token(sdk_token_line_height_body) + gap + gap);
    Rows rows = {gap, sdk_token(sdk_token_border_width), least, 0, sdk_top(point), 0, place};
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        row_step(&rows, sdk_child(node, i), sdk_left(point), sdk_width(size));
    }
    uint32_t total = rows.cursor - sdk_top(point);
    return sdk_size(rows.width < sdk_width(size) ? rows.width : sdk_width(size), total < sdk_height(size) ? total : sdk_height(size));
}
