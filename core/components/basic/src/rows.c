#include "core/frame/names.h"
#include "parts.h"

enum {
    list_horizontal = 2,
    lead_halves = 2
};

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

static uint32_t pad_of(SdkNode child) {
    uint32_t kind = sdk_kind(child);
    bool still = kind <= jui_basic_column || kind == jui_basic_icon || kind == jui_basic_image;
    return still ? sdk_token(sdk_token_gap) * lead_halves : 0;
}

bool basic_has_rows(SdkNode node) {
    if (sdk_number(node, jui_basic_column_rows) == 0) {
        return false;
    }
    uint32_t kind = sdk_kind(node);
    return kind == jui_basic_column || (kind == jui_basic_list && sdk_number(node, jui_basic_list_direction) != list_horizontal);
}

static uint32_t row_height(SdkNode child) {
    uint32_t least = sdk_token(sdk_token_line_height_body) + sdk_token(sdk_token_gap) * lead_halves;
    return larger(larger(least, sdk_token(sdk_token_control_height)), sdk_height(sdk_child_size(child)) + pad_of(child));
}

static void place_row(SdkNode child, SdkPoint start, SdkSize size, bool line) {
    uint32_t lead = pad_of(child) != 0 ? (sdk_height(size) - sdk_height(sdk_child_size(child))) / lead_halves : 0;
    uint32_t answers = sdk_kind(child) == jui_basic_button ? jui_row_answers : 0;
    jui_frame_row(child, (lead & jui_row_lead) | answers | (line ? jui_row_line : 0));
    sdk_place(child, start, size);
}

SdkSize basic_rows_walk(SdkNode node, SdkPoint point, SdkSize size, bool place) {
    uint32_t used = 0;
    uint32_t width = 0;
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (!jui_frame_in_flow(child)) {
            continue;
        }
        if (sdk_child_size(child) == 0) {
            sdk_place(child, point + sdk_point(0, used), 0);
            continue;
        }
        uint32_t height = row_height(child);
        uint32_t line = used != 0 ? sdk_token(sdk_token_border_width) : 0;
        if (place) {
            place_row(child, point + sdk_point(0, used + line), sdk_size(sdk_width(size), height), line != 0);
        }
        used += line + height;
        width = larger(width, sdk_width(sdk_child_size(child)));
    }
    return sdk_size(width < sdk_width(size) ? width : sdk_width(size), used < sdk_height(size) ? used : sdk_height(size));
}
