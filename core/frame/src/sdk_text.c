#include "edit.h"

#include "core/host/host.h"

static JuiBytes shown(SdkNode node, uint32_t slot, uint32_t style) {
    return edit_shown(node, slot, style);
}

static uint32_t plain(uint32_t style) {
    return edit_plain(style);
}

static uint32_t code_points(JuiBytes text) {
    return edit_points(text);
}

SdkSize sdk_text_size(SdkNode node, uint32_t slot, uint32_t style, uint32_t max_width) {
    return context_node(node) ? jui_host_text_size(shown(node, slot, style), plain(style), max_width) : 0;
}

void sdk_ink(SdkNode node, uint32_t style) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->ink_count >= jui_ink_cap) {
        frame->refused++;
        return;
    }
    frame->ink_node[frame->ink_count] = node;
    frame->ink_style[frame->ink_count] = style;
    frame->ink_count++;
}

static uint32_t ink_of(const JuiFrame *frame, SdkNode node) {
    uint32_t current = node;
    for (uint32_t depth = 0; depth < jui_frame_level_cap && current < frame->nodes; depth++) {
        for (uint32_t i = 0; i < frame->ink_count; i++) {
            if (frame->ink_node[i] == current) {
                return frame->ink_style[i];
            }
        }
        current = frame->parent[current] != current ? frame->parent[current] : frame->nodes;
    }
    return sdk_style_body;
}

void sdk_text_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiBytes text = shown(node, slot, style);
    uint32_t width = sdk_width(frame->size[node]);
    JuiRect rect = {point, jui_host_text_size(text, plain(style), width)};
    uint32_t drawn = plain(style) == sdk_style_body ? ink_of(frame, node) : plain(style);
    if (text.length > 0) {
        context_draw(jui_draw_text, rect, drawn, text);
    }
    edit_underline(node, slot, rect, style);
}

uint32_t sdk_text_length(SdkNode node, uint32_t slot) {
    return context_node(node) ? code_points(context_text(node, slot)) : 0;
}

uint32_t sdk_text_offset(SdkNode node, uint32_t slot, uint32_t style, uint32_t index) {
    return context_node(node) ? jui_host_text_offset(shown(node, slot, style), plain(style), index) : 0;
}

uint32_t sdk_text_index(SdkNode node, uint32_t slot, uint32_t style, uint32_t offset) {
    return context_node(node) ? jui_host_text_index(shown(node, slot, style), plain(style), offset) : 0;
}

static uint32_t erased(const Edit *edit, uint32_t kind) {
    JuiBytes text = edit_text(edit);
    if (kind == sdk_edit_erase_back) {
        return jui_host_text_move(text, edit->caret, jui_motion_cluster_previous);
    }
    return kind == sdk_edit_erase_forward ? jui_host_text_move(text, edit->caret, jui_motion_cluster_next) : edit->caret;
}

static bool apply_edit(Edit *edit, uint32_t kind, uint32_t argument) {
    uint8_t encoded[sizeof(uint32_t)];
    JuiBytes insert = {encoded, kind == sdk_edit_insert ? edit_encode(argument, encoded) : 0};
    if (edit->caret != edit->anchor || kind == sdk_edit_insert) {
        return edit_replace(edit, edit_low(edit), edit_high(edit), insert);
    }
    uint32_t reach = erased(edit, kind);
    return edit_replace(edit, context_min(reach, edit->caret), reach > edit->caret ? reach : edit->caret, insert);
}

static uint32_t change_text(uint32_t kind, uint32_t argument) {
    Edit edit;
    if (!edit_open(&edit) || !apply_edit(&edit, kind, argument) || !edit_store(&edit)) {
        return sdk_node_none;
    }
    return edit.caret;
}

static uint32_t move_caret(SdkNode node, uint32_t slot, uint32_t edit, uint32_t argument) {
    JuiFocus *focus = &context_engine()->focus;
    uint32_t total = code_points(context_text(node, slot));
    if (edit == sdk_edit_caret || edit == sdk_edit_anchor) {
        return context_min(edit == sdk_edit_caret ? focus->caret : focus->anchor, total);
    }
    uint32_t caret = context_min(argument, total);
    edit_select(caret, edit == sdk_edit_caret_to ? caret : focus->anchor);
    return focus->caret;
}

uint32_t sdk_text_edit(SdkNode node, uint32_t slot, uint32_t edit, uint32_t argument) {
    bool query = edit == sdk_edit_caret || edit == sdk_edit_anchor;
    if (!context_node(node) || sdk_focused(node) == 0) {
        return query ? 0 : sdk_node_none;
    }
    edit_register(node, slot);
    if (query || edit == sdk_edit_caret_to || edit == sdk_edit_select_to) {
        return move_caret(node, slot, edit, argument);
    }
    return change_text(edit, argument);
}
