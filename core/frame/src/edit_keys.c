#include "edit.h"

#include <string.h>

#include "core/host/host.h"

enum { halves = 2 };

typedef enum {
    act_move,
    act_select,
    act_erase,
    act_all,
    act_copy,
    act_cut,
    act_paste,
    act_break
} Act;

typedef enum {
    to_cluster_previous,
    to_cluster_next,
    to_word_previous,
    to_word_next,
    to_start,
    to_end,
    to_line_start,
    to_line_end,
    to_line_up,
    to_line_down
} Reach;

typedef struct {
    uint32_t key;
    Act act;
    Reach reach;
} Binding;

static const Binding bindings[] = {
    {sdk_key_left, act_move, to_cluster_previous},
    {sdk_key_right, act_move, to_cluster_next},
    {sdk_key_select_left, act_select, to_cluster_previous},
    {sdk_key_select_right, act_select, to_cluster_next},
    {sdk_key_word_left, act_move, to_word_previous},
    {sdk_key_word_right, act_move, to_word_next},
    {sdk_key_select_word_left, act_select, to_word_previous},
    {sdk_key_select_word_right, act_select, to_word_next},
    {sdk_key_up, act_move, to_line_up},
    {sdk_key_down, act_move, to_line_down},
    {sdk_key_select_up, act_select, to_line_up},
    {sdk_key_select_down, act_select, to_line_down},
    {sdk_key_home, act_move, to_line_start},
    {sdk_key_end, act_move, to_line_end},
    {sdk_key_select_home, act_select, to_line_start},
    {sdk_key_select_end, act_select, to_line_end},
    {sdk_key_text_start, act_move, to_start},
    {sdk_key_text_end, act_move, to_end},
    {sdk_key_select_text_start, act_select, to_start},
    {sdk_key_select_text_end, act_select, to_end},
    {sdk_key_backspace, act_erase, to_cluster_previous},
    {sdk_key_delete, act_erase, to_cluster_next},
    {sdk_key_erase_word_back, act_erase, to_word_previous},
    {sdk_key_erase_word_forward, act_erase, to_word_next},
    {sdk_key_select_all, act_all, to_end},
    {sdk_key_copy, act_copy, to_end},
    {sdk_key_cut, act_cut, to_end},
    {sdk_key_paste, act_paste, to_end},
    {sdk_key_enter, act_break, to_line_down},
};

__attribute__((minsize)) static const Binding *binding_of(uint32_t key) {
    for (uint32_t i = 0; i < sizeof bindings / sizeof bindings[0]; i++) {
        if (bindings[i].key == key) {
            return &bindings[i];
        }
    }
    return 0;
}

static bool masked(void) {
    return (edit_flags() & sdk_editor_masked) != 0;
}

static bool one_line(void) {
    return (context_engine()->frame.editor_style & sdk_text_one_line) != 0;
}

static uint32_t line_height(uint32_t style) {
    JuiBytes empty = {0, 0};
    return sdk_height(jui_host_text_size(empty, style, 0));
}

static uint32_t line_left(Reach where, SdkPoint caret) {
    JuiFocus *focus = &context_engine()->focus;
    if (where < to_line_up) {
        return where == to_line_end ? sdk_pack_mask : 0;
    }
    if (focus->caret_column == 0) {
        uint32_t left = sdk_left(caret);
        focus->caret_column = (left < sdk_pack_mask ? left + 1 : sdk_pack_mask) & sdk_pack_mask;
    }
    return focus->caret_column - 1;
}

static uint32_t on_line(const Edit *edit, Reach where, uint32_t line) {
    const JuiEngine *engine = context_engine();
    uint32_t node = engine->frame.editor_node;
    uint32_t style = engine->frame.editor_style;
    SdkPoint caret = sdk_text_point(node, engine->focus.slot, style, edit->caret);
    uint32_t left = line_left(where, caret);
    uint32_t top = sdk_top(caret) + (where == to_line_down ? line : 0);
    if (where == to_line_up && top < line) {
        return 0;
    }
    top -= where == to_line_up ? line : 0;
    uint32_t found = sdk_text_hit(node, engine->focus.slot, style, sdk_point(left, top + line / halves));
    bool stayed = where == to_line_down && sdk_top(sdk_text_point(node, engine->focus.slot, style, found)) == sdk_top(caret);
    return stayed ? edit->points : found;
}

static uint32_t reach_line(const Edit *edit, Reach where) {
    if (one_line()) {
        return where == to_line_start || where == to_line_up ? 0 : edit->points;
    }
    return on_line(edit, where, line_height(edit_plain(context_engine()->frame.editor_style)));
}

static uint32_t reach(const Edit *edit, Reach where) {
    if (where >= to_line_start) {
        return reach_line(edit, where);
    }
    JuiBytes text = edit_text(edit);
    switch (where) {
    case to_cluster_previous: return jui_host_text_move(text, edit->caret, jui_motion_cluster_previous);
    case to_cluster_next: return jui_host_text_move(text, edit->caret, jui_motion_cluster_next);
    case to_word_previous: return masked() ? 0 : jui_host_text_move(text, edit->caret, jui_motion_word_previous);
    case to_word_next: return masked() ? jui_bytes_points(text) : jui_host_text_move(text, edit->caret, jui_motion_word_next);
    case to_start: return 0;
    default: return jui_bytes_points(text);
    }
}

static void place(uint32_t caret, uint32_t anchor, Reach where) {
    JuiFocus *focus = &context_engine()->focus;
    uint16_t column = where >= to_line_up ? focus->caret_column : 0;
    edit_select(caret, anchor);
    focus->caret_column = column;
}

static void move(Edit *edit, Reach where) {
    bool stepping = where == to_cluster_previous || where == to_cluster_next;
    uint32_t edge = where == to_cluster_previous ? edit_low(edit) : edit_high(edit);
    uint32_t target = stepping && edit->caret != edit->anchor ? edge : reach(edit, where);
    place(target, target, where);
}

__attribute__((noinline, minsize)) static void erase(Edit *edit, Reach where) {
    uint32_t target = edit->caret != edit->anchor ? edit->anchor : reach(edit, where);
    uint32_t low = context_min(target, edit->caret);
    uint32_t high = target > edit->caret ? target : edit->caret;
    JuiBytes none = {0, 0};
    bool done = edit_replace(edit, low, high, none) && edit_store(edit);
    (void)done;
}

static void copy(Edit *edit, bool cut) {
    if (edit->caret == edit->anchor || masked()) {
        return;
    }
    JuiEngine *engine = context_engine();
    JuiBytes text = edit_text(edit);
    uint32_t start = jui_bytes_point_at(text, edit_low(edit));
    engine->clip_length = jui_bytes_point_at(text, edit_high(edit)) - start;
    memcpy(engine->clip, text.bytes + start, engine->clip_length);
    engine->requests |= jui_request_copy;
    if (cut) {
        erase(edit, to_end);
    }
}

static void select_to(Edit *edit, Reach where) {
    place(reach(edit, where), edit->anchor, where);
}

static void select_all(Edit *edit, Reach where) {
    edit_select(reach(edit, where), 0);
}

static void copy_only(Edit *edit, Reach where) {
    (void)where;
    copy(edit, false);
}

static void cut_out(Edit *edit, Reach where) {
    (void)where;
    copy(edit, true);
}

static void paste(Edit *edit, Reach where) {
    (void)edit;
    (void)where;
    context_engine()->requests |= jui_request_paste;
}

static void break_line(Edit *edit, Reach where) {
    (void)edit;
    (void)where;
    const JuiEngine *engine = context_engine();
    (void)sdk_text_edit(engine->frame.editor_node, engine->focus.slot, sdk_edit_insert, '\n');
}

static bool needs_lines(const Binding *binding) {
    return binding->act != act_select && binding->reach >= to_line_up;
}

typedef void (*Handler)(Edit *edit, Reach where);

static const Handler handlers[] = {
    [act_move] = move,
    [act_select] = select_to,
    [act_erase] = erase,
    [act_all] = select_all,
    [act_copy] = copy_only,
    [act_cut] = cut_out,
    [act_paste] = paste,
    [act_break] = break_line,
};

bool jui_frame_editor_key(JuiEngine *engine, uint32_t key) {
    jui_frame_enter(engine);
    const Binding *binding = binding_of(key);
    Edit edit;
    if (binding == 0 || (needs_lines(binding) && one_line()) || !edit_open(&edit)) {
        return false;
    }
    engine->focus.compose_start = 0;
    engine->focus.compose_end = 0;
    handlers[binding->act](&edit, binding->reach);
    return true;
}
