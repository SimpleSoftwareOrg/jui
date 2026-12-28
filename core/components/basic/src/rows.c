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

static bool row_lines(SdkNode node) {
    uint32_t slot = sdk_kind(node) == jui_basic_list ? jui_basic_list_row_lines : jui_basic_column_row_lines;
    if (sdk_number(node, slot) != 0) {
        return true;
    }
    return sdk_text_length(node, slot) == 0;
}

bool basic_flush(SdkNode node) {
    return sdk_number(node, jui_basic_button_variant) == jui_basic_variant_borderless && basic_has_rows(sdk_parent(node));
}

static bool text_row(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    for (uint32_t i = 0; i < count; i++) {
        if (sdk_kind(sdk_child(node, i)) != jui_basic_text) {
            return false;
        }
    }
    return count > 1;
}

static bool only_texts(SdkNode node) {
    uint32_t count = sdk_child_count(node);
    for (uint32_t i = 0; i < count; i++) {
        SdkNode child = sdk_child(node, i);
        uint32_t kind = sdk_kind(child);
        if (kind != jui_basic_text && !(kind == jui_basic_row && text_row(child))) {
            return false;
        }
    }
    return count > 1;
}

bool basic_in_row(SdkNode node) {
    SdkNode holder = sdk_parent(node);
    holder = sdk_kind(holder) == jui_basic_row ? sdk_parent(holder) : holder;
    holder = sdk_kind(holder) == jui_basic_column ? sdk_parent(holder) : holder;
    return sdk_kind(holder) == jui_basic_button && basic_flush(holder) && only_texts(node);
}

static bool holds_rows(SdkNode node) {
    for (uint32_t depth = 0; node != 0 && depth < row_depth_limit; depth++) {
        if (basic_has_rows(node)) {
            return true;
        }
        SdkNode inner = 0;
        for (uint32_t i = 0; i < sdk_child_count(node); i++) {
            SdkNode child = sdk_child(node, i);
            inner = sdk_child_size(child) == sdk_child_size(node) ? child : inner;
        }
        node = inner;
    }
    return false;
}

static uint32_t pad_of(SdkNode child) {
    uint32_t kind = sdk_kind(child);
    bool still = kind <= jui_basic_column || kind == jui_basic_icon || kind == jui_basic_image;
    return still && !holds_rows(child) ? sdk_token(sdk_token_gap) * lead_halves : 0;
}

static uint32_t row_height(SdkNode child, uint32_t pad) {
    uint32_t least = sdk_token(sdk_token_line_height_body) + sdk_token(sdk_token_gap) * lead_halves;
    return larger(larger(least, sdk_token(sdk_token_control_height)), sdk_height(sdk_child_size(child)) + pad);
}

static uint32_t gap_between_rows(bool lines, uint32_t used, uint32_t height) {
    return lines && used != 0 && height != 0 ? sdk_token(sdk_token_border_width) : 0;
}

static uint32_t marks_of(uint32_t pad, uint32_t line) {
    return (pad != 0 ? jui_row_lead : 0) | (line != 0 ? jui_row_line : 0);
}

static void place_row(SdkNode child, SdkPoint start, SdkSize size, uint32_t marks) {
    uint32_t lead = (sdk_height(size) - sdk_height(sdk_child_size(child))) / lead_halves & jui_row_lead;
    uint32_t answers = sdk_kind(child) == jui_basic_button ? jui_row_answers : 0;
    jui_frame_row(child, ((lead | jui_row_line) & marks) | answers);
    sdk_place(child, start, size);
}

SdkSize basic_rows_walk(SdkNode node, SdkPoint point, SdkSize size, bool place) {
    uint32_t used = 0;
    uint32_t width = 0;
    bool lines = row_lines(node);
    for (uint32_t i = 0; i < sdk_child_count(node); i++) {
        SdkNode child = sdk_child(node, i);
        if (!jui_frame_in_flow(child)) {
            continue;
        }
        uint32_t pad = pad_of(child);
        uint32_t height = sdk_child_size(child) == 0 ? 0 : row_height(child, pad);
        uint32_t line = gap_between_rows(lines, used, height);
        if (place) {
            place_row(child, point + sdk_point(0, used + line), height == 0 ? 0 : sdk_size(sdk_width(size), height), marks_of(pad, line));
        }
        used += line + height;
        width = larger(width, sdk_width(sdk_child_size(child)));
    }
    return sdk_size(width < sdk_width(size) ? width : sdk_width(size), used < sdk_height(size) ? used : sdk_height(size));
}
