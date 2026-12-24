#include "edit.h"
#include "history.h"

#include <string.h>

#include "core/host/host.h"
#include "core/tables/tables.h"

enum {
    group_digits = 3,
    shape_composed = 1,
    shape_number = 2
};

static void compose(uint32_t start, uint32_t end, JuiBytes over) {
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

static void preedit(Edit *edit, JuiBytes text, uint32_t start, uint32_t end) {
    const JuiFocus *focus = &context_engine()->focus;
    uint32_t low = composing() ? focus->compose_start : edit_low(edit);
    uint32_t high = composing() ? focus->compose_end : edit_high(edit);
    history_hint(jui_change_composing, composing() ? context_engine()->history.caret : history_none);
    if (!edit_replace(edit, low, high, text) || !edit_store(edit)) {
        return;
    }
    compose(low, low + jui_bytes_points(text), edit_text(edit));
    edit_select(low + jui_bytes_points_before(text, end), low + jui_bytes_points_before(text, start));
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

static bool separates(uint8_t sign) {
    return sign == ',' || sign == '.';
}

static bool doubtful(JuiBytes text, uint32_t start, uint32_t point) {
    uint32_t before = point - start;
    bool grouped = text.bytes[point] == ',' && text.length - point - 1 == group_digits;
    return grouped && before > 0 && before <= group_digits && text.bytes[start] != '0';
}

static uint32_t point_in(JuiBytes text, uint32_t start) {
    uint32_t point = text.length;
    for (uint32_t i = start; i < text.length; i++) {
        uint8_t sign = text.bytes[i];
        if (separates(sign) && point == text.length) {
            point = i;
        } else if (sign < '0' || sign > '9') {
            return UINT32_MAX;
        }
    }
    return point;
}

static uint32_t number_shape(JuiBytes text) {
    uint32_t start = text.length > 0 && text.bytes[0] == '-' ? 1 : 0;
    uint32_t point = point_in(text, start);
    if (point > text.length) {
        return 0;
    }
    if (point == text.length) {
        return shape_composed | (point > start ? shape_number : 0);
    }
    bool number = text.length > start + 1 && !doubtful(text, start, point);
    return (text.bytes[point] == '.' ? shape_composed : 0) | (number ? shape_number : 0);
}

static uint32_t committed(Edit *edit, JuiBytes text, uint32_t shape) {
    uint32_t points = jui_bytes_points(text);
    if (points != 1) {
        edit_read();
    }
    if (points > 1 && (shape & shape_number) == 0) {
        compose(0, 0, text);
        return 0;
    }
    commit(edit, text);
    return fitting(edit, text);
}

uint32_t jui_frame_editor_text(JuiEngine *engine, const JuiTextInput *input) {
    jui_frame_enter(engine);
    Edit edit;
    if (!edit_open(&edit)) {
        return input->text.length;
    }
    bool decimal = (edit_flags() & sdk_editor_decimal) != 0;
    uint32_t shape = decimal ? number_shape(input->text) : shape_composed | shape_number;
    if (input->phase == records_text_commit) {
        return committed(&edit, input->text, shape);
    }
    if (input->phase != records_text_preedit) {
        cursor(&edit, input);
    } else if ((shape & shape_composed) != 0) {
        preedit(&edit, input->text, input->start, input->end);
    }
    return 0;
}

void jui_frame_editor_cut(JuiEngine *engine) {
    jui_frame_enter(engine);
    if (jui_frame_editor_at(engine, engine->frame.editor_node)) {
        edit_cut();
    }
}

void jui_frame_editor_unread(JuiEngine *engine) {
    jui_frame_enter(engine);
    if ((edit_flags() & sdk_editor_decimal) != 0) {
        jui_frame_editor_cut(engine);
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

static void pick_word(const Edit *edit, uint32_t index) {
    JuiBytes text = edit_text(edit);
    bool whole = (edit_flags() & sdk_editor_masked) != 0;
    uint32_t start = whole ? 0 : jui_host_text_move(text, index, jui_motion_word_start);
    uint32_t end = whole ? jui_bytes_points(text) : jui_host_text_move(text, index, jui_motion_word_end);
    edit_select(end, start);
}

void jui_frame_editor_pick(JuiEngine *engine, SdkPoint point, JuiPick pick) {
    jui_frame_enter(engine);
    Edit edit;
    if (!edit_open(&edit)) {
        return;
    }
    uint32_t index = index_at(point);
    switch (pick) {
    case jui_pick_caret: edit_select(index, index); break;
    case jui_pick_extend: edit_select(index, edit.anchor); break;
    case jui_pick_word: pick_word(&edit, index); break;
    default: edit_select(jui_bytes_points(edit_text(&edit)), 0); break;
    }
    compose(0, 0, edit_text(&edit));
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

static JuiRect state_caret(const JuiEngine *engine, uint32_t node, bool keys) {
    const JuiFrame *frame = &engine->frame;
    JuiRect whole = {frame->point[node], frame->size[node]};
    return keys ? seen_part(whole, jui_frame_content_shift(frame, node), engine->viewport) : shown_rect(frame, node, frame->caret_rect);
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
    state->caret = state_caret(engine, node, keys);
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
