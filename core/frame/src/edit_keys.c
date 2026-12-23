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
    act_paste
} Act;

typedef enum {
    to_cluster_previous,
    to_cluster_next,
    to_word_previous,
    to_word_next,
    to_start,
    to_end,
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
    {sdk_key_home, act_move, to_start},
    {sdk_key_end, act_move, to_end},
    {sdk_key_select_home, act_select, to_start},
    {sdk_key_select_end, act_select, to_end},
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
};

static const Binding *binding_of(uint32_t key) {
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

static uint32_t vertical(const Edit *edit, int32_t step) {
    const JuiEngine *engine = context_engine();
    uint32_t node = engine->frame.editor_node;
    uint32_t style = edit_plain(engine->frame.editor_style);
    JuiBytes shown = edit_shown(node, engine->focus.slot, engine->frame.editor_style);
    uint32_t width = edit_wrap_width(node);
    SdkPoint caret_point = jui_host_text_point(shown, style, width, edit->caret);
    uint32_t line = line_height(style);
    if (step < 0 && sdk_top(caret_point) < line) {
        return 0;
    }
    uint32_t top = step < 0 ? sdk_top(caret_point) - line : sdk_top(caret_point) + line;
    uint32_t found = jui_host_text_hit(shown, style, width, sdk_point(sdk_left(caret_point), top + line / halves));
    bool stayed = sdk_top(jui_host_text_point(shown, style, width, found)) == sdk_top(caret_point);
    return step > 0 && stayed ? jui_bytes_points(edit_text(edit)) : found;
}

static uint32_t reach(const Edit *edit, Reach where) {
    JuiBytes text = edit_text(edit);
    switch (where) {
    case to_cluster_previous: return jui_host_text_move(text, edit->caret, jui_motion_cluster_previous);
    case to_cluster_next: return jui_host_text_move(text, edit->caret, jui_motion_cluster_next);
    case to_word_previous: return masked() ? 0 : jui_host_text_move(text, edit->caret, jui_motion_word_previous);
    case to_word_next: return masked() ? jui_bytes_points(text) : jui_host_text_move(text, edit->caret, jui_motion_word_next);
    case to_start: return 0;
    case to_line_up: return vertical(edit, -1);
    case to_line_down: return vertical(edit, 1);
    default: return jui_bytes_points(text);
    }
}

static void move(Edit *edit, Reach where) {
    bool stepping = where == to_cluster_previous || where == to_cluster_next;
    uint32_t edge = where == to_cluster_previous ? edit_low(edit) : edit_high(edit);
    uint32_t target = stepping && edit->caret != edit->anchor ? edge : reach(edit, where);
    edit_select(target, target);
}

static void erase(Edit *edit, Reach where) {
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
    edit_select(reach(edit, where), edit->anchor);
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

typedef void (*Handler)(Edit *edit, Reach where);

static const Handler handlers[] = {
    [act_move] = move,
    [act_select] = select_to,
    [act_erase] = erase,
    [act_all] = select_all,
    [act_copy] = copy_only,
    [act_cut] = cut_out,
    [act_paste] = paste,
};

bool jui_frame_editor_key(JuiEngine *engine, uint32_t key) {
    jui_frame_enter(engine);
    const Binding *binding = binding_of(key);
    Edit edit;
    bool lines = binding != 0 && (binding->reach == to_line_up || binding->reach == to_line_down);
    if (binding == 0 || (lines && one_line()) || !edit_open(&edit)) {
        return false;
    }
    engine->focus.compose_start = 0;
    engine->focus.compose_end = 0;
    handlers[binding->act](&edit, binding->reach);
    return true;
}
