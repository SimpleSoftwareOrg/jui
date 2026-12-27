#include "core/frame/names.h"
#include "parts.h"

enum {
    list_horizontal = 2,
    lead_halves = 2,
    row_depth_limit = 3
};

static uint32_t larger(uint32_t first, uint32_t second) {
    return first > second ? first : second;
}

bool basic_has_rows(SdkNode node) {
    if (sdk_number(node, jui_basic_column_rows) == 0) {
        return false;
    }
    uint32_t kind = sdk_kind(node);
    return kind == jui_basic_column || (kind == jui_basic_list && sdk_number(node, jui_basic_list_direction) != list_horizontal);
}

static SdkNode plain_child(SdkNode node) {
    if (sdk_kind(node) != jui_basic_column || (uint32_t)sdk_number(node, jui_basic_stack_align) - 1 < sdk_align_stretch) {
        return 0;
    }
    uint32_t found = 0;
    SdkSize own = sdk_child_size(node);
    for (uint32_t i = 0, count = sdk_child_count(node); i < count; i++) {
        SdkNode sub = sdk_child(node, i);
        SdkSize span = sdk_child_size(sub);
        if (span != 0 && jui_frame_in_flow(sub)) {
            found = found == 0 && span == own ? sub : UINT32_MAX;
        }
    }
    return found == UINT32_MAX ? 0 : found;
}

static uint32_t pad_of(SdkNode child) {
    uint32_t kind = sdk_kind(child);
    if (kind > jui_basic_column && kind != jui_basic_icon && kind != jui_basic_image) {
        return 0;
    }
    for (uint32_t depth = 0; kind == jui_basic_column && depth < row_depth_limit && child != 0; depth++) {
        if (basic_has_rows(child)) {
            return 0;
        }
        child = plain_child(child);
    }
    return sdk_token(sdk_token_gap) * lead_halves;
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
        uint32_t height = sdk_child_size(child) == 0 ? 0 : row_height(child);
        uint32_t line = used != 0 && height != 0 ? sdk_token(sdk_token_border_width) : 0;
        if (place) {
            place_row(child, point + sdk_point(0, used + line), height == 0 ? 0 : sdk_size(sdk_width(size), height), line != 0);
        }
        used += line + height;
        width = larger(width, sdk_width(sdk_child_size(child)));
    }
    return sdk_size(width < sdk_width(size) ? width : sdk_width(size), used < sdk_height(size) ? used : sdk_height(size));
}
