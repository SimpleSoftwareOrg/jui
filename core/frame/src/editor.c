#include "edit.h"
#include "history.h"

#include <string.h>

#include "core/frame/editing.h"
#include "core/host/host.h"
#include "core/tables/tables.h"

enum {
    masked_bytes = 768,
    limit_mask = 0xffff,
    typed_back = 2
};

static uint8_t masked_text[masked_bytes];
static const uint8_t bullet[] = "\xe2\x80\xa2";

static void note_masked(uint32_t node) {
    context_engine()->frame.masked[node / jui_frame_hidden_bits] |= (uint32_t)1 << (node % jui_frame_hidden_bits);
}

static bool masked_node(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && (frame->masked[node / jui_frame_hidden_bits] >> (node % jui_frame_hidden_bits) & 1) != 0;
}

JuiBytes edit_shown(uint32_t node, uint32_t slot, uint32_t style) {
    JuiBytes text = context_text(node, slot);
    if ((style & sdk_text_masked) == 0) {
        return text;
    }
    note_masked(node);
    uint32_t points = jui_bytes_points(text);
    uint32_t used = 0;
    for (uint32_t i = 0; i < points && used + sizeof bullet - 1 <= sizeof masked_text; i++) {
        memcpy(masked_text + used, bullet, sizeof bullet - 1);
        used += sizeof bullet - 1;
    }
    JuiBytes masked = {masked_text, used};
    return masked;
}

uint32_t edit_plain(uint32_t style) {
    return style & (sdk_text_masked - 1);
}

uint32_t edit_shift(uint32_t node, uint32_t slot, uint32_t style) {
    const JuiFrame *frame = &context_engine()->frame;
    bool owner = (style & sdk_text_one_line) != 0 && frame->shift_node == node && frame->shift_slot == slot;
    return owner ? frame->text_shift : 0;
}

bool jui_frame_editor_at(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    if (node == jui_row_none || node != frame->editor_node || node >= frame->nodes) {
        return false;
    }
    return engine->focus.row == frame->row[node] && engine->focus.item == frame->item[node];
}

static void compose_check(JuiFocus *focus, JuiBytes text) {
    if (focus->compose_end > focus->compose_start && jui_bytes_hash(text) != focus->compose_over) {
        focus->compose_start = 0;
        focus->compose_end = 0;
    }
}

void edit_register(uint32_t node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    if (sdk_focused(node) == 0) {
        return;
    }
    engine->frame.editor_node = node;
    if (engine->focus.slot != slot) {
        engine->focus.slot = slot;
        engine->focus.compose_start = 0;
        engine->focus.compose_end = 0;
    }
    compose_check(&engine->focus, context_text(node, slot));
    if (engine->focus.select_all) {
        engine->focus.select_all = false;
        engine->focus.caret = jui_bytes_points(context_text(node, slot));
        engine->focus.anchor = 0;
    }
}

static void mark_editor(JuiFrame *frame, uint32_t node, uint32_t flags) {
    if (frame->editor_mark_count >= jui_editor_cap) {
        frame->refused++;
        return;
    }
    frame->editor_marks[frame->editor_mark_count] = node;
    frame->editor_mark_flags[frame->editor_mark_count] = flags;
    frame->editor_mark_count++;
}

void sdk_text_editor(SdkNode node, uint32_t slot, uint32_t flags) {
    if (!context_node(node)) {
        return;
    }
    context_engine()->frame.text_editors[node / jui_frame_hidden_bits] |= (uint32_t)1 << (node % jui_frame_hidden_bits);
    if (flags != 0) {
        mark_editor(&context_engine()->frame, node, flags);
    }
    edit_register(node, slot);
}

void sdk_key_editor(SdkNode node, uint32_t flags) {
    if (!context_node(node)) {
        return;
    }
    mark_editor(&context_engine()->frame, node, flags | edit_key_editor);
    edit_register(node, sdk_slot_count);
}

static uint32_t marked_flags(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->editor_mark_count; i++) {
        if (frame->editor_marks[i] == node) {
            return frame->editor_mark_flags[i];
        }
    }
    return 0;
}

uint32_t edit_flags(void) {
    const JuiEngine *engine = context_engine();
    const JuiFrame *frame = &engine->frame;
    return marked_flags(frame, frame->editor_node) | (masked_node(frame, frame->editor_node) ? sdk_editor_masked : 0);
}

bool jui_frame_wants_keyboard(JuiEngine *engine) {
    JuiEditState state;
    uint32_t closed = sdk_editor_own_keys | sdk_editor_read_only | sdk_editor_disabled;
    return jui_frame_edit_state(engine, &state) && (state.flags & closed) == 0;
}

bool edit_masked(uint32_t node) {
    const JuiFrame *frame = &context_engine()->frame;
    return masked_node(frame, node) || (marked_flags(frame, node) & sdk_editor_masked) != 0;
}

bool edit_open(Edit *edit) {
    JuiEngine *engine = context_engine();
    uint32_t node = engine->frame.editor_node;
    if (!jui_frame_editor_at(engine, node) || (edit_flags() & edit_key_editor) != 0) {
        return false;
    }
    JuiBytes text = context_text(node, engine->focus.slot);
    if (text.length > jui_edit_bytes) {
        return false;
    }
    compose_check(&engine->focus, text);
    memcpy(engine->edit, text.bytes, text.length);
    uint32_t total = jui_bytes_points(text);
    Edit opened = {engine->edit, text.length, context_min(engine->focus.caret, total), context_min(engine->focus.anchor, total)};
    *edit = opened;
    return true;
}

static bool writable(const Edit *edit, JuiBytes before) {
    uint32_t flags = edit_flags();
    uint32_t limit = flags >> sdk_editor_limit_shift & limit_mask;
    uint32_t points = jui_bytes_points(edit_text(edit));
    bool fits = limit == 0 || points <= limit || points <= jui_bytes_points(before);
    return (flags & (sdk_editor_read_only | sdk_editor_disabled)) == 0 && fits;
}

static bool spacing(JuiBytes text, uint32_t index) {
    uint32_t byte = jui_bytes_point_at(text, index);
    return byte < text.length && (text.bytes[byte] == ' ' || text.bytes[byte] == '\t' || text.bytes[byte] == '\n');
}

static uint32_t change_kind(const Edit *edit, JuiBytes before) {
    const JuiFocus *focus = &context_engine()->focus;
    uint32_t was = jui_bytes_points(before);
    uint32_t now = jui_bytes_points(edit_text(edit));
    if (focus->caret != focus->anchor) {
        return jui_change_other;
    }
    if (now == was + 1) {
        return jui_change_typing;
    }
    return now < was ? jui_change_erasing : jui_change_other;
}

static void hint(const Edit *edit, JuiBytes before) {
    const JuiHistory *line = &context_engine()->history;
    if (line->hint != jui_change_other) {
        return;
    }
    uint32_t kind = change_kind(edit, before);
    JuiBytes text = edit_text(edit);
    bool word = kind == jui_change_typing && edit->caret >= typed_back && !spacing(text, edit->caret - 1) && spacing(text, edit->caret - typed_back);
    history_hint(kind, word ? history_none : context_engine()->focus.caret);
}

static void write_text(const Edit *edit, JuiBytes before, JuiBytes path) {
    LocalValue value = {records_value_string, 0, edit_text(edit)};
    hint(edit, before);
    context_write(context_engine()->frame.editor_node, path, &value);
    context_engine()->frame.editor_changed = true;
    history_caret(edit_masked(context_engine()->frame.editor_node) ? history_none : edit->caret);
}

static bool store_changed(const Edit *edit, JuiBytes before, uint32_t node) {
    JuiEngine *engine = context_engine();
    JuiBytes path = {0, 0};
    if (!writable(edit, before)) {
        return false;
    }
    if (engine->focus.slot == sdk_ref_local) {
        bool kept = context_local_put(node, edit_text(edit));
        engine->frame.editor_changed = engine->frame.editor_changed || kept;
        return kept;
    }
    if (!context_slot_path(node, engine->focus.slot, &path)) {
        return false;
    }
    write_text(edit, before, path);
    return true;
}

bool edit_store(const Edit *edit) {
    JuiEngine *engine = context_engine();
    uint32_t node = engine->frame.editor_node;
    JuiBytes before = context_text(node, engine->focus.slot);
    bool same = before.length == edit->length && (edit->length == 0 || memcmp(before.bytes, edit->bytes, edit->length) == 0);
    if (!same && !store_changed(edit, before, node)) {
        history_hint(jui_change_other, history_none);
        return false;
    }
    history_hint(jui_change_other, history_none);
    engine->focus.caret = edit->caret;
    engine->focus.anchor = edit->anchor;
    return true;
}

void edit_select(uint32_t caret, uint32_t anchor) {
    JuiFocus *focus = &context_engine()->focus;
    if ((edit_flags() & sdk_editor_disabled) == 0) {
        focus->caret = caret;
        focus->anchor = anchor;
    }
}

static uint32_t shown_offset(uint32_t node, uint32_t slot, uint32_t style, uint32_t index) {
    uint32_t offset = jui_host_text_offset(edit_shown(node, slot, style), edit_plain(style), index);
    uint32_t shift = edit_shift(node, slot, style);
    return offset > shift ? offset - shift : 0;
}

static void underline_run(JuiRect rect, uint32_t left, uint32_t right, uint32_t top) {
    uint32_t thickness = sdk_token(sdk_token_caret_width);
    uint32_t below = top > thickness ? top - thickness : 0;
    JuiRect line = {sdk_point(sdk_left(rect.point) + left, sdk_top(rect.point) + below), sdk_size(right > left ? right - left : 0, thickness)};
    context_draw(jui_draw_rect, line, sdk_box_caret, (JuiBytes){0, 0});
}

static JuiBytes glyph_before(JuiBytes text, uint32_t index) {
    uint32_t from = jui_bytes_point_at(text, index - 1);
    JuiBytes glyph = {text.bytes + from, jui_bytes_point_at(text, index) - from};
    return glyph;
}

static void underline_lines(uint32_t node, uint32_t slot, JuiRect rect, uint32_t style) {
    const JuiFocus *focus = &context_engine()->focus;
    JuiBytes text = edit_shown(node, slot, style);
    SdkPoint start = sdk_text_point(node, slot, style, focus->compose_start);
    for (uint32_t i = focus->compose_start + 1; i <= focus->compose_end; i++) {
        SdkPoint here = sdk_text_point(node, slot, style, i);
        if (i < focus->compose_end && sdk_top(here) == sdk_top(start)) {
            continue;
        }
        JuiBytes glyph = glyph_before(text, i);
        SdkPoint last = sdk_text_point(node, slot, style, i - 1);
        uint32_t right = sdk_left(last) + jui_host_text_offset(glyph, edit_plain(style), 1);
        underline_run(rect, sdk_left(start), right, sdk_top(start) + sdk_height(jui_host_text_size(glyph, edit_plain(style), 0)));
        start = here;
    }
}

void edit_underline(uint32_t node, uint32_t slot, JuiRect rect, uint32_t style) {
    JuiEngine *engine = context_engine();
    const JuiFocus *focus = &engine->focus;
    if (sdk_focused(node) == 0 || slot != focus->slot) {
        return;
    }
    engine->frame.editor_point = rect.point;
    engine->frame.editor_style = style;
    if (focus->compose_end <= focus->compose_start) {
        return;
    }
    if ((style & sdk_text_one_line) == 0) {
        underline_lines(node, slot, rect, style);
        return;
    }
    uint32_t start_x = shown_offset(node, slot, style, focus->compose_start);
    uint32_t end_x = shown_offset(node, slot, style, focus->compose_end);
    underline_run(rect, start_x, end_x, sdk_height(rect.size));
}

static uint32_t common_prefix(JuiBytes now, JuiBytes was, uint32_t shorter) {
    uint32_t prefix = 0;
    while (prefix < shorter && now.bytes[prefix] == was.bytes[prefix]) {
        prefix++;
    }
    return prefix;
}

void edit_follow(const Edit *old) {
    JuiEngine *engine = context_engine();
    JuiBytes now = context_text(engine->frame.editor_node, engine->focus.slot);
    JuiBytes was = edit_text(old);
    uint32_t shorter = now.length < was.length ? now.length : was.length;
    uint32_t prefix = common_prefix(now, was, shorter);
    if (prefix == shorter && now.length == was.length) {
        return;
    }
    uint32_t suffix = 0;
    while (suffix < shorter - prefix && now.bytes[now.length - 1 - suffix] == was.bytes[was.length - 1 - suffix]) {
        suffix++;
    }
    uint32_t caret = jui_bytes_points_before(now, now.length - suffix);
    engine->frame.editor_changed = true;
    engine->focus.caret = caret;
    engine->focus.anchor = caret;
}
