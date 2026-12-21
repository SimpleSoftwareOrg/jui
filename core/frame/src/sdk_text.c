#include "edit.h"

#include <string.h>

#include "core/host/host.h"

enum {
    utf8_tail_mask = 0xC0,
    utf8_tail = 0x80,
    halves = 2,
    ellipsis_bytes = 3
};

static const uint8_t ellipsis_mark[ellipsis_bytes] = {0xE2, 0x80, 0xA6};
static uint8_t fitted_bytes[jui_frame_text_bytes];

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

static uint32_t room(const JuiFrame *frame, uint32_t node, SdkPoint point) {
    uint32_t inset = sdk_left(point) > sdk_left(frame->point[node]) ? sdk_left(point) - sdk_left(frame->point[node]) : 0;
    uint32_t width = sdk_width(frame->size[node]);
    return width > inset * halves ? width - inset * halves : 0;
}

static uint32_t first_shown(JuiBytes text, uint32_t style, uint32_t shift, uint32_t *offset) {
    uint32_t index = 0;
    uint32_t points = code_points(text);
    while (index < points && jui_host_text_offset(text, style, index) < shift) {
        index++;
    }
    *offset = jui_host_text_offset(text, style, index);
    return index;
}

static uint32_t byte_of(JuiBytes text, uint32_t index) {
    uint32_t byte = 0;
    for (uint32_t seen = 0; byte < text.length && seen < index; seen++) {
        byte++;
        while (byte < text.length && (text.bytes[byte] & utf8_tail_mask) == utf8_tail) {
            byte++;
        }
    }
    return byte;
}

static JuiBytes with_ellipsis(JuiBytes text, uint32_t index) {
    uint32_t limit = jui_frame_text_bytes - ellipsis_bytes;
    uint32_t end = byte_of(text, index);
    end = end < limit ? end : limit;
    if (end > 0) {
        memcpy(fitted_bytes, text.bytes, end);
    }
    memcpy(fitted_bytes + end, ellipsis_mark, ellipsis_bytes);
    JuiBytes result = {fitted_bytes, end + ellipsis_bytes};
    return result;
}

static bool text_fits(JuiBytes text, uint32_t style, uint32_t width, uint32_t height) {
    if ((style & sdk_text_one_line) != 0) {
        return sdk_width(jui_host_text_size(text, plain(style), 0)) <= width;
    }
    SdkSize size = jui_host_text_size(text, plain(style), width);
    return sdk_width(size) <= width && sdk_height(size) <= height;
}

static JuiBytes search_fit(JuiBytes text, uint32_t style, uint32_t width, uint32_t height) {
    uint32_t low = 0;
    uint32_t high = code_points(text);
    while (low < high) {
        uint32_t middle = low + (high - low + 1) / halves;
        JuiBytes candidate = with_ellipsis(text, middle);
        if (text_fits(candidate, style, width, height)) {
            low = middle;
        } else {
            high = middle - 1;
        }
    }
    return with_ellipsis(text, low);
}

static JuiBytes fitted_text(JuiBytes text, uint32_t style, uint32_t width, uint32_t height) {
    if (text.length == 0 || text_fits(text, style, width, height)) {
        return text;
    }
    JuiBytes mark = {ellipsis_mark, ellipsis_bytes};
    if (!text_fits(mark, style, width, height)) {
        JuiBytes empty = {0, 0};
        return empty;
    }
    return search_fit(text, style, width, height);
}

static SdkSize fitted_size(JuiBytes text, uint32_t style, uint32_t width) {
    return (style & sdk_text_one_line) != 0 ? jui_host_text_size(text, plain(style), 0)
                                            : jui_host_text_size(text, plain(style), width);
}

static JuiBytes fitted(uint32_t node, SdkPoint point, uint32_t style, JuiBytes text) {
    uint32_t space = room(&context_engine()->frame, node, point);
    uint32_t index = jui_host_text_index(text, plain(style), space);
    while (index > 0 && jui_host_text_offset(text, plain(style), index) > space) {
        index--;
    }
    JuiBytes kept = {text.bytes, byte_of(text, index)};
    return kept;
}

static JuiBytes scrolled(uint32_t node, uint32_t slot, SdkPoint point, uint32_t style) {
    JuiEngine *engine = context_engine();
    JuiFrame *frame = &engine->frame;
    JuiBytes text = shown(node, slot, style);
    if ((style & sdk_text_one_line) == 0) {
        return text;
    }
    if (sdk_focused(node) == 0 || slot != engine->focus.slot) {
        return fitted(node, point, style, text);
    }
    uint32_t caret = jui_host_text_offset(text, plain(style), engine->focus.caret) + sdk_token(sdk_token_caret_width);
    uint32_t space = room(frame, node, point);
    uint32_t offset = 0;
    uint32_t index = first_shown(text, plain(style), caret > space ? caret - space : 0, &offset);
    frame->shift_node = node;
    frame->shift_slot = slot;
    frame->text_shift = offset;
    return fitted(node, point, style, (JuiBytes){text.bytes + byte_of(text, index), text.length - byte_of(text, index)});
}

void sdk_text_draw(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style) {
    if (!context_node(node)) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    JuiBytes text = scrolled(node, slot, point, style);
    uint32_t width = (style & sdk_text_one_line) != 0 ? 0 : room(frame, node, point);
    JuiRect rect = {point, jui_host_text_size(text, plain(style), width)};
    uint32_t drawn = plain(style) == sdk_style_body ? ink_of(frame, node) : plain(style);
    if (text.length > 0) {
        context_draw(jui_draw_text, rect, drawn, text);
    }
    edit_underline(node, slot, rect, style);
}

void sdk_text_draw_width(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style_width) {
    if (!context_node(node)) {
        return;
    }
    uint32_t style = style_width & sdk_pack_mask;
    uint32_t width = style_width >> sdk_text_width_shift;
    JuiFrame *frame = &context_engine()->frame;
    JuiBytes source = shown(node, slot, style);
    JuiBytes text = fitted_text(source, style, width, sdk_height(frame->size[node]));
    JuiRect rect = {point, fitted_size(text, style, width)};
    if (text.length > 0) {
        uint32_t drawn = plain(style) == sdk_style_body ? ink_of(frame, node) : plain(style);
        context_draw(jui_draw_text, rect, drawn, text);
    }
}

uint32_t sdk_text_length(SdkNode node, uint32_t slot) {
    return context_node(node) ? code_points(context_text(node, slot)) : 0;
}

uint32_t sdk_text_offset(SdkNode node, uint32_t slot, uint32_t style, uint32_t index) {
    if (!context_node(node)) {
        return 0;
    }
    uint32_t offset = jui_host_text_offset(shown(node, slot, style), plain(style), index);
    uint32_t shift = edit_shift(node, slot, style);
    return offset > shift ? offset - shift : 0;
}

uint32_t sdk_text_index(SdkNode node, uint32_t slot, uint32_t style, uint32_t offset) {
    return context_node(node) ? jui_host_text_index(shown(node, slot, style), plain(style), offset + edit_shift(node, slot, style)) : 0;
}

uint32_t edit_wrap_width(SdkNode node) {
    const JuiFrame *frame = &context_engine()->frame;
    for (uint32_t i = 0; i < frame->draw_count; i++) {
        if (frame->draws[i].kind == jui_draw_text && frame->draws[i].node == node) {
            return room(frame, node, frame->draws[i].point);
        }
    }
    return sdk_width(frame->size[node]);
}

SdkPoint sdk_text_point(SdkNode node, uint32_t slot, uint32_t style, uint32_t index) {
    if (!context_node(node)) {
        return sdk_point(0, 0);
    }
    if ((style & sdk_text_one_line) != 0) {
        return sdk_point(sdk_text_offset(node, slot, style, index), 0);
    }
    return jui_host_text_point(shown(node, slot, style), plain(style), edit_wrap_width(node), index);
}

uint32_t sdk_text_hit(SdkNode node, uint32_t slot, uint32_t style, SdkPoint point) {
    if (!context_node(node)) {
        return 0;
    }
    if ((style & sdk_text_one_line) != 0) {
        return sdk_text_index(node, slot, style, sdk_left(point));
    }
    return jui_host_text_hit(shown(node, slot, style), plain(style), edit_wrap_width(node), point);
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
