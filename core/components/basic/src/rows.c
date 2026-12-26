#include "core/frame/names.h"
#include "parts.h"

enum {
    list_horizontal = 2,
    lead_halves = 2
};

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static bool fills(SdkNode child) {
    uint32_t kind = sdk_kind(child);
    return kind == jui_basic_button || kind == jui_basic_list;
}

bool basic_has_rows(SdkNode node) {
    uint32_t kind = sdk_kind(node);
    bool vertical = kind == jui_basic_column || (kind == jui_basic_list && sdk_number(node, jui_basic_list_direction) != list_horizontal);
    return vertical && sdk_number(node, jui_basic_column_rows) != 0;
}

SdkSize basic_rows_walk(SdkNode node, SdkPoint point, SdkSize size, bool place) {
    uint32_t gap = sdk_token(sdk_token_gap);
    uint32_t least = larger(sdk_token(sdk_token_control_height), sdk_token(sdk_token_line_height_body) + gap + gap);
    uint32_t used = 0;
    uint32_t width = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        SdkSize own = sdk_child_size(child);
        if (own == 0 || !jui_frame_in_flow(child)) {
            continue;
        }
        uint32_t height = fills(child) ? larger(least, sdk_height(own)) : larger(least, sdk_height(own) + gap + gap);
        used += used != 0 ? sdk_token(sdk_token_border_width) : 0;
        if (place) {
            jui_frame_row(child, fills(child) ? 0 : (height - sdk_height(own)) / lead_halves, used != 0);
            sdk_place(child, sdk_point(sdk_left(point), sdk_top(point) + used), sdk_size(sdk_width(size), height));
        }
        used += height;
        width = larger(width, sdk_width(own));
    }
    return sdk_size(width < sdk_width(size) ? width : sdk_width(size), used < sdk_height(size) ? used : sdk_height(size));
}
