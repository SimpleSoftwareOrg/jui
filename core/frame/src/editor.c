#include "edit.h"
#include "history.h"

#include <string.h>

#include "core/frame/editing.h"
#include "core/host/host.h"
#include "core/tables/tables.h"
#include "rt/conv.h"

enum {
    masked_bytes = 768,
    limit_mask = 0xffff
};

static uint8_t masked_text[masked_bytes];
static const uint8_t bullet[] = "\xe2\x80\xa2";

_Static_assert(sdk_slot_count < UINT8_MAX, "a masked node keeps its slot and one more in a byte");

static void note_masked(uint32_t node, uint32_t slot) {
    context_engine()->frame.masked[node] = conv_at_most_u8(context_min(slot, sdk_slot_count) + 1);
}

static bool masked_node(const JuiFrame *frame, uint32_t node) {
    return node < frame->nodes && frame->masked[node] != 0;
}

JuiBytes edit_shown(uint32_t node, uint32_t slot, uint32_t style) {
    JuiBytes text = context_text(node, slot);
    if ((style & sdk_text_masked) == 0) {
        return text;
    }
    note_masked(node, slot);
    uint32_t points = jui_bytes_points(text);
    uint32_t used = 0;
    for (uint32_t i = 0; i < points && used + sizeof bullet - 1 <= sizeof masked_text; i++) {
        memcpy(masked_text + used, bullet, sizeof bullet - 1);
        used += sizeof bullet - 1;
    }
    JuiBytes masked = {masked_text, used};
    return masked;
}

_Static_assert(sdk_style_count <= sdk_text_masked, "a style stays below the flags");
_Static_assert((sdk_tone_count - 1) << sdk_text_tone_shift <= sdk_text_tones, "a tone stays within its bits");
_Static_assert(sdk_text_masked - 1 + sdk_text_masked + sdk_text_one_line + sdk_text_uncut + sdk_text_slid + sdk_text_tones + sdk_text_strong == sdk_pack_mask,
               "style, flags, tone and strong share no bit with each other or with the width");

uint32_t edit_plain(uint32_t style) {
    return style & (sdk_text_masked - 1 + sdk_text_tones + sdk_text_strong);
}

uint32_t edit_shift(uint32_t node, uint32_t slot, uint32_t style) {
    const JuiFrame *frame = &context_engine()->frame;
    bool owner = (style & sdk_text_one_line) != 0 && frame->shift_node == node && frame->shift_slot == slot;
    return owner ? frame->text_shift : 0;
}

__attribute__((noinline)) bool jui_frame_editor_at(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    if (node == jui_row_none || node != frame->editor_node || node >= frame->nodes) {
        return false;
    }
    return engine->focus.row == frame->row[node] && engine->focus.item == frame->item[node];
}

bool jui_frame_unchosen(const JuiEngine *engine) {
    return engine->focus.keyboard == jui_focus_opened && !jui_frame_editor_at(engine, engine->frame.editor_node);
}

static void compose_check(JuiFocus *focus, JuiBytes text) {
    if (focus->compose_end > focus->compose_start && jui_bytes_hash(text) != focus->compose_over) {
        focus->compose_start = 0;
        focus->compose_end = 0;
    }
}

static void caret_to(uint32_t caret, uint32_t anchor) {
    JuiFocus *focus = &context_engine()->focus;
    focus->caret = caret;
    focus->anchor = anchor;
    focus->caret_column = 0;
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
        caret_to(jui_bytes_points(context_text(node, slot)), 0);
    }
}

static void keep_flags(uint32_t node, uint32_t slot, uint32_t flags) {
    if ((flags & sdk_editor_masked) != 0) {
        note_masked(node, slot);
    }
    if (sdk_focused(node) != 0) {
        JuiEngine *engine = context_engine();
        bool fixed = engine->call_fixed && (slot != sdk_ref_local || engine->call_catalog != jui_catalog_basic);
        engine->frame.editor_flags = flags | (fixed ? sdk_editor_read_only : 0);
    }
}

void sdk_text_editor(SdkNode node, uint32_t slot, uint32_t flags) {
    if (!context_node(node)) {
        return;
    }
    context_engine()->frame.text_editors[node / jui_frame_hidden_bits] |= (uint32_t)1 << (node % jui_frame_hidden_bits);
    keep_flags(node, slot, flags);
    context_local_yields(node, (flags & sdk_editor_yields) != 0);
    edit_register(node, slot);
}

void sdk_key_editor(SdkNode node, uint32_t flags) {
    if (!context_node(node)) {
        return;
    }
    keep_flags(node, sdk_slot_count, flags | edit_key_editor);
    edit_register(node, sdk_slot_count);
}

uint32_t edit_flags(void) {
    const JuiFrame *frame = &context_engine()->frame;
    return frame->editor_flags | (masked_node(frame, frame->editor_node) ? sdk_editor_masked : 0);
}

bool jui_frame_wants_keyboard(JuiEngine *engine) {
    JuiEditState state;
    uint32_t closed = sdk_editor_own_keys | sdk_editor_read_only | sdk_editor_disabled;
    return !engine->focus.muted && jui_frame_edit_state(engine, &state) && (state.flags & closed) == 0;
}

bool edit_masked(uint32_t node) {
    return masked_node(&context_engine()->frame, node);
}

uint32_t jui_frame_value_node(JuiEngine *engine, uint32_t node, uint32_t slot) {
    jui_frame_enter(engine);
    JuiBytes path = {0, 0};
    return context_slot_path(node, slot, &path) ? jui_data_find(&engine->data, engine->frame.context[node], path) : jui_data_none;
}

bool edit_open(Edit *edit) {
    JuiEngine *engine = context_engine();
    uint32_t node = engine->frame.editor_node;
    engine->edit_noted.length = 0;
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
    Edit opened = {engine->edit, text.length, context_min(engine->focus.caret, total), context_min(engine->focus.anchor, total), total, total, 0};
    *edit = opened;
    return true;
}

static uint32_t most_points(void) {
    return edit_flags() >> sdk_editor_limit_shift & limit_mask;
}

static void mark_cut(uint32_t mark) {
    JuiEngine *engine = context_engine();
    JuiFocus *focus = &engine->focus;
    JuiBytes text = context_text(engine->frame.editor_node, focus->slot);
    uint32_t limit = most_points();
    bool closed = (edit_flags() & (sdk_editor_read_only | sdk_editor_disabled)) != 0;
    if (!closed && (limit == 0 || jui_bytes_points(text) < limit)) {
        focus->cut_row = focus->row;
        focus->cut_item = focus->item;
        focus->cut_text = mark;
    }
}

void edit_cut(void) {
    JuiEngine *engine = context_engine();
    JuiBytes text = context_text(engine->frame.editor_node, engine->focus.slot);
    mark_cut((edit_flags() & sdk_editor_decimal) != 0 ? edit_unread : jui_bytes_hash(text));
}

void edit_mark_money(void) {
    JuiFocus *focus = &context_engine()->focus;
    bool unread = focus->cut_text == edit_unread && focus->cut_row == focus->row && focus->cut_item == focus->item;
    if (!unread) {
        mark_cut(edit_money);
    }
}

static bool holds_unread(uint32_t mark) {
    return mark == edit_unread || mark == edit_money;
}

void edit_read(void) {
    JuiFocus *focus = &context_engine()->focus;
    focus->cut_text = holds_unread(focus->cut_text) ? 0 : focus->cut_text;
}

uint32_t edit_loss(uint32_t node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    JuiFocus *focus = &engine->focus;
    JuiBytes text = context_text(node, slot);
    if (text.length > jui_edit_bytes) {
        return sdk_loss_closed;
    }
    bool here = engine->frame.row[node] == focus->cut_row && engine->frame.item[node] == focus->cut_item;
    if (here && holds_unread(focus->cut_text)) {
        bool left = sdk_focused(node) == 0;
        uint32_t kept = focus->cut_text;
        focus->cut_text = left ? 0 : kept;
        return !left && kept == edit_unread ? sdk_loss_unread : sdk_loss_none;
    }
    return here && jui_bytes_hash(text) == focus->cut_text ? sdk_loss_cut : sdk_loss_none;
}

static bool writable(const Edit *edit) {
    uint32_t flags = edit_flags();
    uint32_t limit = most_points();
    bool fits = limit == 0 || edit->points <= limit || edit->points <= edit->opened;
    return (flags & (sdk_editor_read_only | sdk_editor_disabled)) == 0 && fits;
}

static bool spacing(uint8_t byte) {
    return byte == ' ' || byte == '\t' || byte == '\n';
}

static bool begins_word(const Edit *edit) {
    return edit->place > 0 && spacing(edit->bytes[edit->place - 1]) && !spacing(edit->bytes[edit->place]);
}

static uint32_t change_kind(const Edit *edit) {
    const JuiFocus *focus = &context_engine()->focus;
    if (focus->caret != focus->anchor) {
        return jui_change_other;
    }
    if (edit->points == edit->opened + 1) {
        return jui_change_typing;
    }
    return edit->points < edit->opened ? jui_change_erasing : jui_change_other;
}

static void hint(const Edit *edit) {
    const JuiHistory *line = &context_engine()->history;
    if (line->hint != jui_change_other) {
        return;
    }
    uint32_t kind = change_kind(edit);
    bool word = kind == jui_change_typing && begins_word(edit);
    history_hint(kind, word ? history_none : context_engine()->focus.caret);
}

static bool write_text(const Edit *edit, JuiBytes path) {
    LocalValue value = {records_value_string, 0, edit_text(edit)};
    hint(edit);
    uint32_t node = context_engine()->frame.editor_node;
    context_write(node, path, &value);
    if (context_text(node, context_engine()->focus.slot).length != edit->length) {
        edit_cut();
        return false;
    }
    context_engine()->frame.editor_changed = true;
    jui_frame_say(context_engine(), jui_row_none, jui_said_nothing);
    history_caret(edit_masked(node) ? history_none : edit->caret);
    return true;
}

static bool store_changed(const Edit *edit, uint32_t node) {
    JuiEngine *engine = context_engine();
    JuiBytes path = {0, 0};
    if (!writable(edit)) {
        return false;
    }
    if (engine->focus.slot == sdk_ref_local) {
        hint(edit);
        bool kept = context_local_put(node, edit_text(edit));
        engine->frame.editor_changed = engine->frame.editor_changed || kept;
        return kept;
    }
    if (!context_slot_path(node, engine->focus.slot, &path)) {
        return false;
    }
    return write_text(edit, path);
}

bool edit_store(const Edit *edit) {
    JuiEngine *engine = context_engine();
    uint32_t node = engine->frame.editor_node;
    bool deletes = engine->history.hint != jui_change_composing && edit->points <= edit->opened;
    JuiBytes before = context_text(node, engine->focus.slot);
    bool same = before.length == edit->length && (edit->length == 0 || memcmp(before.bytes, edit->bytes, edit->length) == 0);
    if (!same && !store_changed(edit, node)) {
        history_hint(jui_change_other, history_none);
        return false;
    }
    if (deletes) {
        edit_read();
    }
    if (engine->focus.slot != sdk_ref_local || !engine->frame.editor_changed) {
        history_hint(jui_change_other, history_none);
    }
    caret_to(edit->caret, edit->anchor);
    return true;
}

void edit_select(uint32_t caret, uint32_t anchor) {
    if ((edit_flags() & sdk_editor_disabled) == 0) {
        caret_to(caret, anchor);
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

typedef struct {
    JuiBytes was;
    JuiBytes now;
    uint32_t start;
    uint32_t was_end;
    uint32_t now_end;
} Replaced;

static bool replaced_part(JuiBytes was, JuiBytes now, Replaced *part) {
    uint32_t shorter = context_min(now.length, was.length);
    uint32_t prefix = 0;
    while (prefix < shorter && now.bytes[prefix] == was.bytes[prefix]) {
        prefix++;
    }
    uint32_t suffix = 0;
    while (suffix < shorter - prefix && now.bytes[now.length - 1 - suffix] == was.bytes[was.length - 1 - suffix]) {
        suffix++;
    }
    *part = (Replaced){was, now, prefix, was.length - suffix, now.length - suffix};
    return prefix < shorter || now.length != was.length;
}

void edit_follow(const Edit *old) {
    JuiEngine *engine = context_engine();
    JuiBytes now = context_text(engine->frame.editor_node, engine->focus.slot);
    Replaced part;
    if (replaced_part(edit_text(old), now, &part)) {
        uint32_t caret = jui_bytes_points_before(now, part.now_end);
        engine->frame.editor_changed = true;
        caret_to(caret, caret);
    }
}

void jui_frame_editor_note(JuiEngine *engine) {
    jui_frame_enter(engine);
    Edit edit;
    uint32_t noted = edit_open(&edit) ? edit.length + 1 : 0;
    engine->edit_noted = (JuiEditNoted){noted, engine->focus.row, engine->focus.item};
}

static bool noted_here(JuiEngine *engine, JuiEditNoted noted) {
    bool same = noted.length != 0 && noted.row == engine->focus.row && noted.item == engine->focus.item;
    return same && jui_frame_editor_at(engine, engine->frame.editor_node);
}

static uint32_t carried(const Replaced *part, uint32_t place, uint32_t other) {
    uint32_t byte = jui_bytes_point_at(part->was, place);
    bool before = byte < part->start || (byte == part->start && place < other);
    uint32_t end = byte < part->was_end ? part->now_end : byte - part->was_end + part->now_end;
    return before ? place : jui_bytes_points_before(part->now, end);
}

bool jui_frame_editor_carry(JuiEngine *engine) {
    JuiEditNoted noted = engine->edit_noted;
    engine->edit_noted.length = 0;
    if (!noted_here(engine, noted)) {
        return false;
    }
    JuiBytes was = {engine->edit, noted.length - 1};
    JuiBytes now = context_text(engine->frame.editor_node, engine->focus.slot);
    JuiFocus *focus = &engine->focus;
    Replaced part;
    if (!replaced_part(was, now, &part)) {
        return false;
    }
    uint32_t caret = carried(&part, focus->caret, focus->anchor);
    uint32_t anchor = carried(&part, focus->anchor, focus->caret);
    bool moved = caret != focus->caret || anchor != focus->anchor;
    focus->caret = caret;
    focus->anchor = anchor;
    return moved;
}

void jui_frame_editor_settled(JuiEngine *engine) {
    jui_frame_enter(engine);
    history_hint(jui_change_other, history_none);
    if (engine->focus.slot == sdk_ref_local) {
        history_caret(edit_masked(engine->frame.editor_node) ? history_none : engine->focus.caret);
    }
}
