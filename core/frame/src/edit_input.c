#include "edit.h"
#include "history.h"
#include "number.h"

#include <string.h>

#include "core/host/host.h"
#include "core/tables/tables.h"

__attribute__((noinline, minsize)) static void compose(uint32_t start, uint32_t end, JuiBytes over) {
    JuiFocus *focus = &context_engine()->focus;
    focus->compose_over = jui_bytes_hash(over);
    focus->compose_start = start < end ? start : 0;
    focus->compose_end = start < end ? end : 0;
}

static bool composing(void) {
    const JuiFocus *focus = &context_engine()->focus;
    return focus->compose_end > focus->compose_start;
}

static void commit(Edit *edit, JuiBytes text) {
    const JuiFocus *focus = &context_engine()->focus;
    if (!composing()) {
        history_hint(jui_bytes_points(text) > 1 ? jui_change_pasting : jui_change_other, history_none);
        return;
    }
    uint32_t start = focus->compose_start;
    uint32_t end = focus->compose_end;
    compose(0, 0, edit_text(edit));
    edit_select(end, start);
    history_hint(jui_change_composing, context_engine()->history.caret);
    context_engine()->frame.editor_changed = true;
    JuiBytes none = {0, 0};
    bool removed = text.length == 0 && edit_replace(edit, start, end, none) && edit_store(edit);
    (void)removed;
}

static bool preedit(Edit *edit, const JuiTextInput *input) {
    const JuiFocus *focus = &context_engine()->focus;
    JuiBytes text = input->text;
    bool held = composing();
    uint32_t low = held ? focus->compose_start : edit_low(edit);
    uint32_t high = held ? focus->compose_end : edit_high(edit);
    if (held || input->phase == records_text_preedit) {
        history_hint(jui_change_composing, held ? context_engine()->history.caret : history_none);
    }
    if (!edit_replace(edit, low, high, text) || !edit_store(edit)) {
        return false;
    }
    compose(low, low + jui_bytes_points(text), edit_text(edit));
    edit_select(low + jui_bytes_points_before(text, input->end), low + jui_bytes_points_before(text, input->start));
    return true;
}

static void surrounding(Edit *edit, uint32_t before, uint32_t after) {
    JuiBytes text = edit_text(edit);
    uint32_t low = edit_low(edit);
    uint32_t high = edit_high(edit);
    uint32_t low_byte = jui_bytes_point_at(text, low);
    uint32_t from = jui_bytes_points_before(text, low_byte > before ? low_byte - before : 0);
    uint32_t until = jui_bytes_points_before(text, jui_bytes_point_at(text, high) + after);
    JuiBytes none = {0, 0};
    compose(0, 0, edit_text(edit));
    bool done = edit_replace(edit, high, until, none) && edit_replace(edit, from, low, none);
    edit->anchor = from;
    edit->caret = from + high - low;
    done = done && edit_store(edit);
    (void)done;
}

static void region(const Edit *edit, uint32_t start, uint32_t end) {
    JuiBytes text = edit_text(edit);
    uint32_t low = jui_bytes_points_before(text, start < end ? start : end);
    uint32_t high = jui_bytes_points_before(text, start < end ? end : start);
    compose(low, high, text);
}

static void cursor(Edit *edit, const JuiTextInput *input) {
    JuiBytes text = edit_text(edit);
    if (input->phase == records_text_selection) {
        edit_select(jui_bytes_points_before(text, input->end), jui_bytes_points_before(text, input->start));
    } else if (input->phase == records_text_compose_region) {
        region(edit, input->start, input->end);
    } else if (input->phase == records_text_delete_surrounding) {
        surrounding(edit, input->start, input->end);
    }
}

static uint32_t fitting(const Edit *edit, JuiBytes text) {
    const JuiFocus *focus = &context_engine()->focus;
    JuiBytes held = edit_text(edit);
    uint32_t caret = jui_bytes_point_at(held, focus->caret);
    uint32_t anchor = jui_bytes_point_at(held, focus->anchor);
    uint32_t room = edit_room(edit, context_min(caret, anchor), caret > anchor ? caret : anchor);
    if (text.length <= room) {
        return text.length;
    }
    uint32_t after = jui_bytes_points_before(text, room + 1);
    return jui_bytes_point_at(text, jui_host_text_move(text, after, jui_motion_cluster_previous));
}

static bool blocked(const Edit *edit) {
    const JuiFocus *focus = &context_engine()->focus;
    bool unread = focus->cut_text == edit_unread || focus->cut_text == edit_money;
    return edit->length > 0 && unread && focus->cut_row == focus->row && focus->cut_item == focus->item && edit->caret == edit->anchor;
}

static bool composes(const JuiTextInput *input, JuiBytes read) {
    bool same = read.length == input->text.length && memcmp(read.bytes, input->text.bytes, read.length) == 0;
    return input->phase == records_text_commit || same;
}

static bool readable(const Edit *edit, JuiTextInput *input, bool *money) {
    JuiBytes read = number_read(input->text, money);
    bool good = read.bytes != 0 && (read.length == 0 || !blocked(edit)) && composes(input, read);
    if (good) {
        input->text = read;
    }
    if (good && read.length > 0) {
        edit_read();
        return true;
    }
    if (input->phase == records_text_commit) {
        compose(0, 0, read);
    }
    return false;
}

static uint32_t committed(Edit *edit, JuiBytes text) {
    edit_read();
    commit(edit, text);
    return fitting(edit, text);
}

static void replaced(Edit *edit, JuiTextInput *input) {
    bool written = input->phase == records_text_commit;
    input->start = written ? input->text.length : input->start;
    input->end = written ? input->text.length : input->end;
    bool kept = preedit(edit, input);
    if (written) {
        compose(0, 0, input->text);
        context_engine()->frame.editor_changed = kept;
        input->text.length = kept ? 0 : input->text.length;
    }
}

static void decimal_text(Edit *edit, JuiTextInput *input) {
    bool money = false;
    if (readable(edit, input, &money)) {
        replaced(edit, input);
    }
    if (input->phase == records_text_commit && money && edit_low(edit) > 0) {
        edit_mark_money();
    }
}

uint32_t jui_frame_editor_text(JuiEngine *engine, JuiTextInput *input) {
    jui_frame_enter(engine);
    Edit edit;
    if (!edit_open(&edit)) {
        return input->text.length;
    }
    bool decimal = (edit_flags() & sdk_editor_decimal) != 0 && input->text.length > 0;
    bool written = input->phase == records_text_commit;
    if (!written && input->phase != records_text_preedit) {
        cursor(&edit, input);
    } else if (written && !decimal) {
        return committed(&edit, input->text);
    } else if (decimal) {
        decimal_text(&edit, input);
    } else {
        replaced(&edit, input);
    }
    return 0;
}

__attribute__((minsize)) void jui_frame_editor_cut(JuiEngine *engine) {
    jui_frame_enter(engine);
    if (jui_frame_editor_at(engine, engine->frame.editor_node)) {
        edit_cut();
    }
}

static uint32_t lines_at(const JuiFrame *frame, uint32_t slot, SdkPoint inner) {
    uint32_t node = frame->editor_node;
    uint32_t left = sdk_left(inner) > sdk_left(frame->editor_point) ? sdk_left(inner) - sdk_left(frame->editor_point) : 0;
    uint32_t top = sdk_top(inner) > sdk_top(frame->editor_point) ? sdk_top(inner) - sdk_top(frame->editor_point) : 0;
    JuiBytes shown = edit_shown(node, slot, frame->editor_style);
    return jui_host_text_hit(shown, edit_plain(frame->editor_style), edit_wrap_width(node), sdk_point(left, top));
}

static uint32_t index_at(SdkPoint point) {
    const JuiEngine *engine = context_engine();
    const JuiFrame *frame = &engine->frame;
    SdkPoint inner = point;
    bool seen = jui_frame_content_point(frame, frame->editor_node, point, &inner);
    (void)seen;
    if ((frame->editor_style & sdk_text_one_line) == 0) {
        return lines_at(frame, engine->focus.slot, inner);
    }
    uint32_t left = sdk_left(inner);
    uint32_t origin = sdk_left(frame->editor_point);
    JuiBytes shown = edit_shown(frame->editor_node, engine->focus.slot, frame->editor_style);
    uint32_t shift = edit_shift(frame->editor_node, engine->focus.slot, frame->editor_style);
    return jui_host_text_index(shown, edit_plain(frame->editor_style), (left > origin ? left - origin : 0) + shift);
}

static uint32_t word_anchor(JuiBytes text, const Edit *edit) {
    return edit->caret < edit->anchor ? jui_host_text_move(text, edit->anchor, jui_motion_cluster_previous) : edit->anchor;
}

static void pick_words(JuiBytes text, uint32_t first, uint32_t index) {
    if ((edit_flags() & sdk_editor_masked) != 0) {
        edit_select(jui_bytes_points(text), 0);
        return;
    }
    uint32_t start = jui_host_text_move(text, index, jui_motion_word_start);
    uint32_t from = jui_host_text_move(text, first, jui_motion_word_start);
    uint32_t end = jui_host_text_move(text, start < from ? first : index, jui_motion_word_end);
    edit_select(start < from ? start : end, start < from ? end : from);
}

void jui_frame_editor_pick(JuiEngine *engine, SdkPoint point, JuiPick pick) {
    jui_frame_enter(engine);
    Edit edit;
    if (!edit_open(&edit)) {
        return;
    }
    JuiBytes text = edit_text(&edit);
    uint32_t index = index_at(point);
    bool words = pick == jui_pick_word || (pick == jui_pick_extend && !engine->focus.finger && engine->focus.clicks > 1);
    if (words) {
        pick_words(text, pick == jui_pick_word ? index : word_anchor(text, &edit), index);
    } else if (pick == jui_pick_all) {
        edit_select(jui_bytes_points(text), 0);
    } else {
        edit_select(index, pick == jui_pick_caret ? index : edit.anchor);
    }
    compose(0, 0, text);
}

static uint32_t lessened(uint32_t value, int32_t amount) {
    int64_t rest = (int64_t)value - amount;
    return jui_unsigned_part(rest < sdk_pack_mask ? rest : sdk_pack_mask);
}

static JuiRect shown_rect(const JuiFrame *frame, uint32_t node, JuiRect rect) {
    JuiShift shift = jui_frame_content_shift(frame, node);
    JuiRect shown = {sdk_point(lessened(sdk_left(rect.point), shift.across), lessened(sdk_top(rect.point), shift.down)), rect.size};
    return shown;
}

static uint32_t within(uint32_t value, int32_t amount, uint32_t room) {
    return context_min(lessened(value, amount), room);
}

static JuiRect seen_part(JuiRect rect, JuiShift shift, SdkSize room) {
    uint32_t left = within(sdk_left(rect.point), shift.across, sdk_width(room));
    uint32_t top = within(sdk_top(rect.point), shift.down, sdk_height(room));
    uint32_t right = within(sdk_left(rect.point) + sdk_width(rect.size), shift.across, sdk_width(room));
    uint32_t bottom = within(sdk_top(rect.point) + sdk_height(rect.size), shift.down, sdk_height(room));
    JuiRect seen = {sdk_point(left, top), sdk_size(right - left, bottom - top)};
    return seen;
}

static SdkPoint caret_inside(const JuiFrame *frame, uint32_t slot) {
    uint32_t shift = edit_shift(frame->editor_node, slot, frame->editor_style);
    SdkPoint caret = frame->caret_rect.point;
    return sdk_point(sdk_left(caret) + shift - sdk_left(frame->editor_point), sdk_top(caret) - sdk_top(frame->editor_point));
}

static void tell_caret(const JuiEngine *engine, JuiEditState *state, bool keys) {
    const JuiFrame *frame = &engine->frame;
    uint32_t node = frame->editor_node;
    JuiRect whole = {frame->point[node], frame->size[node]};
    state->caret = keys ? seen_part(whole, jui_frame_content_shift(frame, node), engine->viewport) : shown_rect(frame, node, frame->caret_rect);
    state->caret_inside = keys ? 0 : caret_inside(frame, engine->focus.slot);
}

bool jui_frame_edit_state(JuiEngine *engine, JuiEditState *state) {
    jui_frame_enter(engine);
    memset(state, 0, sizeof *state);
    uint32_t node = engine->frame.editor_node;
    if (!jui_frame_editor_at(engine, node)) {
        return false;
    }
    const JuiFocus *focus = &engine->focus;
    bool keys = (edit_flags() & edit_key_editor) != 0;
    JuiBytes text = keys ? (JuiBytes){0, 0} : context_text(node, focus->slot);
    uint32_t lines = keys || (engine->frame.editor_style & sdk_text_one_line) != 0 ? 0 : sdk_editor_lines;
    state->flags = (edit_flags() & ~(uint32_t)edit_key_editor) | lines;
    state->text = (state->flags & sdk_editor_masked) != 0 ? (JuiBytes){0, 0} : text;
    state->selection_start = jui_bytes_point_at(text, focus->anchor);
    state->selection_end = jui_bytes_point_at(text, focus->caret);
    state->compose_start = jui_bytes_point_at(text, focus->compose_start);
    state->compose_end = jui_bytes_point_at(text, focus->compose_end);
    tell_caret(engine, state, keys);
    return true;
}

JuiBytes jui_frame_selection(JuiEngine *engine) {
    JuiEditState state;
    JuiBytes none = {0, 0};
    if (!jui_frame_edit_state(engine, &state) || state.text.length == 0) {
        return none;
    }
    uint32_t low = context_min(state.selection_start, state.selection_end);
    uint32_t high = state.selection_start > state.selection_end ? state.selection_start : state.selection_end;
    JuiBytes selected = {state.text.bytes + low, high - low};
    return selected;
}
