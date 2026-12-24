#include "edit.h"

#include "core/frame/refuse.h"
#include <string.h>

#include "core/host/host.h"

enum {
    utf8_tail_mask = 0xC0,
    utf8_tail = 0x80,
    halves = 2,
    ellipsis_bytes = 3,
    first_break = 0x0A,
    last_break = 0x0D
};

static const uint8_t ellipsis_mark[ellipsis_bytes] = {0xE2, 0x80, 0xA6};

static JuiBytes shown(SdkNode node, uint32_t slot, uint32_t style) {
    return edit_shown(node, slot, style);
}

static uint32_t plain(uint32_t style) {
    return edit_plain(style);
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
        jui_frame_refuse(frame, jui_limit_marks, jui_ink_cap, node);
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
    uint32_t points = jui_bytes_points(text);
    while (index < points && jui_host_text_offset(text, style, index) < shift) {
        index++;
    }
    *offset = jui_host_text_offset(text, style, index);
    return index;
}

static JuiBytes with_ellipsis(JuiBytes text, uint32_t index) {
    return context_cut_text((JuiBytes){text.bytes, jui_bytes_point_at(text, index)});
}

static SdkSize fitted_size(JuiBytes text, uint32_t style, uint32_t width) {
    return (style & sdk_text_one_line) != 0 ? jui_host_text_size(text, plain(style), 0)
                                            : jui_host_text_size(text, plain(style), width);
}

static bool holds(SdkSize space, SdkSize size, uint32_t style) {
    return sdk_width(size) <= sdk_width(space) && ((style & sdk_text_one_line) != 0 || sdk_height(size) <= sdk_height(space));
}

static bool text_fits(JuiBytes text, uint32_t style, SdkSize space) {
    return holds(space, fitted_size(text, style, sdk_width(space)), style);
}

static JuiBytes until_break(JuiBytes text) {
    uint32_t length = 0;
    while (length < text.length && (text.bytes[length] < first_break || text.bytes[length] > last_break)) {
        length++;
    }
    return (JuiBytes){text.bytes, length};
}

static JuiBytes cut_to_fit(JuiBytes text, uint32_t style, SdkSize space) {
    uint32_t width = sdk_width(space);
    uint32_t height = sdk_height(space);
    SdkSize mark = jui_host_text_size((JuiBytes){ellipsis_mark, ellipsis_bytes}, plain(style), 0);
    uint32_t line = sdk_height(mark);
    if (!holds(space, mark, style)) {
        return (JuiBytes){0, 0};
    }
    SdkPoint last = sdk_point(0, height - height % line - 1);
    uint32_t start = (style & sdk_text_one_line) != 0 ? 0 : jui_host_text_hit(text, plain(style), width, last);
    uint32_t byte = jui_bytes_point_at(text, start);
    JuiBytes rest = until_break((JuiBytes){text.bytes + byte, text.length - byte});
    uint32_t kept = jui_host_text_index(rest, plain(style), width - sdk_width(mark));
    kept += jui_bytes_point_at(rest, kept) < rest.length ? 1 : 0;
    while (kept > 0 && !text_fits(with_ellipsis(rest, kept), style, sdk_size(width, line))) {
        kept--;
    }
    return with_ellipsis(text, start + kept);
}

JuiBytes edit_held(JuiBytes text, uint32_t style, uint32_t width) {
    return cut_to_fit(text, style | sdk_text_one_line, sdk_size(width, sdk_pack_mask));
}

static JuiBytes fitted(uint32_t node, SdkPoint point, uint32_t style, JuiBytes text) {
    uint32_t space = room(&context_engine()->frame, node, point);
    uint32_t index = jui_host_text_index(text, plain(style), space);
    while (index > 0 && jui_host_text_offset(text, plain(style), index) > space) {
        index--;
    }
    JuiBytes kept = {text.bytes, jui_bytes_point_at(text, index)};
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
    return fitted(node, point, style, (JuiBytes){text.bytes + jui_bytes_point_at(text, index), text.length - jui_bytes_point_at(text, index)});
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

static void draw_whole(SdkNode node, JuiRect rect, uint32_t style_width, JuiBytes text) {
    JuiFrame *frame = &context_engine()->frame;
    bool slid = (style_width & sdk_text_slid) != 0;
    uint32_t moved = slid ? style_width >> sdk_text_width_shift << sdk_text_width_shift : 0;
    uint32_t style = plain(style_width & sdk_pack_mask);
    uint32_t clip = frame->clip[frame->current];
    frame->clip[frame->current] = slid ? frame->inner[node] : clip;
    context_draw(jui_draw_text, rect, (style == sdk_style_body ? ink_of(frame, node) : style) | moved, text);
    frame->clip[frame->current] = clip;
}

void sdk_text_draw_width(SdkNode node, uint32_t slot, SdkPoint point, uint32_t style_width) {
    if (!context_node(node)) {
        return;
    }
    uint32_t style = style_width & sdk_pack_mask;
    uint32_t width = style_width >> sdk_text_width_shift;
    JuiFrame *frame = &context_engine()->frame;
    SdkSize space = sdk_size(width, sdk_height(frame->size[node]));
    JuiBytes text = shown(node, slot, style);
    JuiRect rect = {point, fitted_size(text, style, width)};
    if (text.length > 0 && (style & sdk_text_uncut) == 0 && !holds(space, rect.size, style)) {
        text = cut_to_fit(text, style, space);
        rect.size = fitted_size(text, style, width);
    }
    if (text.length > 0) {
        draw_whole(node, rect, style_width, text);
    }
}

uint32_t sdk_text_length(SdkNode node, uint32_t slot) {
    return context_node(node) ? jui_bytes_points(context_text(node, slot)) : 0;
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
    for (uint32_t i = frame->draw_count; i > 0; i--) {
        if (frame->draws[i - 1].kind == jui_draw_text && frame->draws[i - 1].node == node) {
            return room(frame, node, frame->draws[i - 1].point);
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

static bool breaks_line(uint32_t kind, uint32_t argument) {
    bool one_line = (context_engine()->frame.editor_style & sdk_text_one_line) != 0;
    return one_line && kind == sdk_edit_insert && (argument == '\n' || argument == '\r');
}

static uint32_t change_text(uint32_t kind, uint32_t argument) {
    Edit edit;
    if (breaks_line(kind, argument) || !edit_open(&edit) || !apply_edit(&edit, kind, argument) || !edit_store(&edit)) {
        return sdk_node_none;
    }
    return edit.caret;
}

static uint32_t move_caret(SdkNode node, uint32_t slot, uint32_t edit, uint32_t argument) {
    JuiFocus *focus = &context_engine()->focus;
    uint32_t total = jui_bytes_points(context_text(node, slot));
    if (edit == sdk_edit_caret || edit == sdk_edit_anchor) {
        return context_min(edit == sdk_edit_caret ? focus->caret : focus->anchor, total);
    }
    uint32_t caret = context_min(argument, total);
    edit_select(caret, edit == sdk_edit_caret_to ? caret : focus->anchor);
    return focus->caret;
}

uint32_t sdk_text_edit(SdkNode node, uint32_t slot, uint32_t edit, uint32_t argument) {
    if (edit == sdk_edit_loss) {
        return context_node(node) ? edit_loss(node, slot) : sdk_loss_none;
    }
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
