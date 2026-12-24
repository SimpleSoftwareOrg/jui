#include "parts.h"

static const uint32_t editor_style = sdk_style_body | sdk_text_one_line;

uint32_t form_editor_hit(SdkNode node, uint32_t slot, SdkPoint where) {
    uint32_t padding = sdk_token(sdk_token_control_padding);
    uint32_t left = sdk_left(where) > padding ? sdk_left(where) - padding : 0;
    return sdk_text_hit(node, slot, editor_style, sdk_point(left, 0));
}

static uint32_t offset_of(SdkNode node, uint32_t slot, uint32_t edit) {
    return sdk_text_offset(node, slot, editor_style, sdk_text_edit(node, slot, edit, 0));
}

void form_editor_caret(SdkNode node, uint32_t slot, SdkPoint text, uint32_t value) {
    uint32_t caret = offset_of(node, slot, sdk_edit_caret);
    uint32_t anchor = offset_of(node, slot, sdk_edit_anchor);
    uint32_t line = sdk_token(sdk_token_line_height_body);
    uint32_t low = form_less(caret, anchor);
    if (caret != anchor) {
        SdkSize marked = sdk_size(form_more(caret, anchor) - low, line);
        sdk_rect(sdk_point(sdk_left(text) + low, sdk_top(text)), marked, sdk_box_selection);
    }
    if (sdk_writes(node, value) != 0) {
        SdkSize bar = sdk_size(sdk_token(sdk_token_caret_width), line);
        sdk_rect(sdk_point(sdk_left(text) + caret, sdk_top(text)), bar, sdk_box_caret);
    }
}
