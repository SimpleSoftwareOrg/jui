#include "items.h"

#include "core/frame/refuse.h"
#include "core/frame/window.h"
#include <string.h>

enum {
    key_cap = 255,
    record_room = 64
};

static const uint8_t id_field[] = {'i', 'd'};

typedef struct {
    uint8_t bytes[key_cap];
    uint32_t length;
} KeyText;

typedef struct {
    uint32_t used;
    uint32_t count;
} Staged;

static KeyText key_text;

uint32_t jui_frame_selection_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->selection_count; i++) {
        if (frame->selections[i].node == node) {
            return i;
        }
    }
    return jui_row_none;
}

void sdk_selection(SdkNode node, uint32_t slot, uint32_t flags) {
    if (!context_node(node) || slot >= sdk_slot_count || jui_frame_selection_of(&context_engine()->frame, node) != jui_row_none) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    if (frame->selection_count >= jui_selection_cap) {
        jui_frame_refuse(frame, jui_limit_marks, jui_selection_cap, node);
        return;
    }
    JuiSelectionMark *mark = &frame->selections[frame->selection_count];
    mark->node = node;
    mark->slot = slot;
    mark->flags = flags;
    frame->selection_count++;
}

void sdk_open_item(SdkNode node, uint32_t slot) {
    if (!context_node(node) || slot >= sdk_slot_count) {
        return;
    }
    JuiFrame *frame = &context_engine()->frame;
    frame->open_node = node;
    frame->open_slot = slot;
}

uint32_t jui_frame_selection_items(const JuiEngine *engine, uint32_t node) {
    uint32_t list = node < engine->frame.nodes ? jui_frame_list_of(engine, node) : jui_data_none;
    return list == jui_data_none ? 0 : jui_data_count(&engine->data, list);
}

static void keep_key(JuiBytes text) {
    key_text.length = text.length <= key_cap ? text.length : 0;
    if (key_text.length > 0) {
        memcpy(key_text.bytes, text.bytes, key_text.length);
    }
}

static bool scalar(const JuiValue *value) {
    return value->type == jui_type_string || value->type == jui_type_number || value->type == jui_type_bool;
}

static bool find_key(JuiEngine *engine, uint32_t list, uint32_t index) {
    uint32_t item = jui_data_item(&engine->data, list, index);
    JuiValue value;
    jui_expr_at(&engine->data, item, &value);
    JuiBytes key = {id_field, sizeof id_field};
    if (value.type == jui_type_node) {
        JuiExprStore store = {&engine->expr, &engine->data};
        jui_expr_key_raw(&store, &value, &key, &value);
    }
    uint32_t mark = engine->expr.scratch_used;
    JuiBytes text = {0, 0};
    bool found = scalar(&value) && jui_expr_text_raw(&engine->expr, &value, &text) == jui_expr_ok && text.length > 0;
    if (found) {
        keep_key(text);
    } else {
        key_text.length = items_digits(key_text.bytes, index);
    }
    engine->expr.scratch_used = mark;
    return item != jui_data_none && key_text.length > 0;
}

static JuiBytes key_bytes(void) {
    return (JuiBytes){key_text.bytes, key_text.length};
}

static const JuiSelectionMark *mark_of(uint32_t node) {
    if (!context_node(node)) {
        return 0;
    }
    const JuiFrame *frame = &context_engine()->frame;
    uint32_t index = jui_frame_selection_of(frame, node);
    return index == jui_row_none ? 0 : &frame->selections[index];
}

uint32_t sdk_selected(SdkNode node, uint32_t item) {
    const JuiSelectionMark *mark = mark_of(node);
    if (mark == 0) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t list = jui_frame_list_of(engine, node);
    if (list == jui_data_none || item >= jui_data_count(&engine->data, list) || !find_key(engine, list, item)) {
        return 0;
    }
    JuiValue selected;
    context_eval(node, mark->slot, &selected);
    return items_find(&selected, key_bytes()) != jui_row_none ? 1 : 0;
}

enum { open_row_reach = 3 };

static bool open_key_matches(JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    JuiValue open;
    context_eval(frame->open_node, frame->open_slot, &open);
    JuiBytes text = {0, 0};
    if (jui_expr_text_raw(&engine->expr, &open, &text) != jui_expr_ok) {
        return false;
    }
    JuiBytes key = key_bytes();
    return text.length == key.length && (text.length == 0 || memcmp(text.bytes, key.bytes, text.length) == 0);
}

bool jui_frame_row_open(uint32_t node) {
    JuiEngine *engine = context_engine();
    const JuiFrame *frame = &engine->frame;
    if (frame->open_node == jui_row_none || (frame->rows[node] & jui_row_answers) == 0) {
        return false;
    }
    uint32_t parent = frame->parent[node];
    for (uint32_t depth = 0; depth < open_row_reach && parent != jui_row_none; depth++) {
        uint32_t list = jui_frame_list_of(engine, parent);
        if (list != jui_data_none) {
            return find_key(engine, list, frame->index[node]) && open_key_matches(engine);
        }
        parent = frame->parent[parent];
    }
    return false;
}

__attribute__((noinline, minsize)) static void stage(Staged *staged, JuiBytes text) {
    uint8_t *payload = context_engine()->payload;
    uint32_t length = text.length;
    if (length == 0 || length > key_cap || staged->used + sizeof length + length > jui_payload_bytes || staged->count >= jui_selection_keys) {
        return;
    }
    memcpy(payload + staged->used, &length, sizeof length);
    memcpy(payload + staged->used + sizeof length, text.bytes, length);
    staged->used += sizeof length + length;
    staged->count++;
}

static void stage_range(Staged *staged, uint32_t list, uint32_t first, uint32_t last) {
    JuiEngine *engine = context_engine();
    for (uint32_t i = first; i <= last && staged->count < jui_selection_keys; i++) {
        if (find_key(engine, list, i)) {
            stage(staged, key_bytes());
        }
    }
}

static void stage_toggle(Staged *staged, const JuiSelectionMark *mark) {
    JuiValue list;
    context_eval(mark->node, mark->slot, &list);
    uint32_t found = items_find(&list, key_bytes());
    uint32_t count = jui_expr_length_raw(&context_engine()->data, &list);
    for (uint32_t i = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        if (i != found && items_text(&list, i, &text)) {
            stage(staged, text);
        }
    }
    if (found == jui_row_none) {
        stage(staged, key_bytes());
    }
}

static void put_quiet(LocalBatch *batch, JuiBytes path, const LocalValue *value) {
    const RecordsWriter *writer = &batch->writer;
    if (writer->capacity - writer->used < sizeof(RecordsDataWrite) + path.length + value->text.length + record_room) {
        uint32_t surface = batch->surface;
        context_batch_apply(batch);
        records_writer_open(&batch->writer, context_engine()->local, sizeof context_engine()->local, context_engine()->input_cause);
        batch->surface = surface;
    }
    context_batch_put(batch, path, value);
}

static void put_staged_items(LocalBatch *batch, ItemPath *path, const uint8_t *payload, uint32_t count) {
    for (uint32_t i = 0, offset = 0; i < count; i++) {
        uint32_t length = 0;
        memcpy(&length, payload + offset, sizeof length);
        LocalValue text = {records_value_string, 0, {payload + offset + sizeof length, length}};
        put_quiet(batch, items_path(path, i), &text);
        offset += sizeof length + length;
    }
}

static bool write_staged(uint32_t node, JuiBytes base, const Staged *staged) {
    ItemPath path;
    if (!items_open(&path, base)) {
        return false;
    }
    LocalBatch batch;
    context_batch_open(&batch, node);
    batch.mode = context_history_quiet;
    LocalValue array = {records_value_array, 0, {0, 0}};
    put_quiet(&batch, items_array(&path), &array);
    put_staged_items(&batch, &path, context_engine()->payload, staged->count);
    context_batch_apply(&batch);
    return true;
}

typedef struct {
    uint32_t list;
    uint32_t count;
    uint32_t item;
    const JuiSelectionMark *mark;
} Gesture;

__attribute__((minsize)) static bool stage_gesture(const Gesture *gesture, uint32_t how, Staged *staged) {
    JuiEngine *engine = context_engine();
    uint32_t item = gesture->item;
    if (how == sdk_select_all) {
        stage_range(staged, gesture->list, 0, gesture->count - 1);
    }
    if (how == sdk_select_all || how == sdk_select_none) {
        return true;
    }
    if (item >= gesture->count || !find_key(engine, gesture->list, item)) {
        return false;
    }
    if (how == sdk_select_toggle) {
        stage_toggle(staged, gesture->mark);
        return true;
    }
    uint32_t anchor = how == sdk_select_range ? context_min(engine->focus.anchor, gesture->count - 1) : item;
    stage_range(staged, gesture->list, context_min(anchor, item), anchor < item ? item : anchor);
    return true;
}

static bool run_gesture(const Gesture *gesture, uint32_t how, Staged *staged) {
    return gesture->count > 0 && stage_gesture(gesture, how, staged);
}

static uint32_t chosen_how(const JuiSelectionMark *mark, uint32_t how) {
    if ((mark->flags & sdk_selection_multiple) != 0 || how == sdk_select_none) {
        return how;
    }
    return sdk_select_only;
}

__attribute__((minsize)) uint32_t sdk_select(SdkNode node, uint32_t item, uint32_t how) {
    const JuiSelectionMark *mark = mark_of(node);
    JuiBytes base = {0, 0};
    if (mark == 0 || !context_slot_path(node, mark->slot, &base)) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t chosen = chosen_how(mark, how);
    Gesture gesture = {jui_frame_list_of(engine, node), jui_frame_selection_items(engine, node), item, mark};
    Staged staged = {0};
    if (!run_gesture(&gesture, chosen, &staged) || !write_staged(node, base, &staged)) {
        return 0;
    }
    engine->focus.anchor = chosen == sdk_select_only || chosen == sdk_select_toggle ? item : engine->focus.anchor;
    return 1;
}

__attribute__((noinline, minsize)) uint32_t jui_frame_selection_container(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t parent = node < frame->nodes ? frame->parent[node] : jui_row_none;
    if (parent == jui_row_none || jui_frame_selection_of(frame, parent) == jui_row_none) {
        return jui_row_none;
    }
    return jui_frame_list_of(engine, parent) != jui_data_none ? parent : jui_row_none;
}

bool jui_frame_selection_chosen(const JuiEngine *engine, uint32_t node) {
    uint32_t container = jui_frame_selection_container(engine, node);
    return container != jui_row_none && sdk_selected(container, engine->frame.index[node]) != 0;
}

static void row_line(const JuiFrame *frame, uint32_t node) {
    uint32_t line = sdk_token(sdk_token_border_width);
    SdkPoint start = frame->point[node] - sdk_point(frame->beside >> 1, line);
    sdk_rect(start, sdk_size(sdk_width(frame->size[node]) + frame->beside, line), sdk_box_divider);
}

static void selection_box(uint32_t node, uint32_t container, JuiRect ground) {
    const JuiFrame *frame = &context_engine()->frame;
    sdk_focus(node, ground.point, ground.size);
    sdk_hover_takes(node, 1);
    if (sdk_selected(container, frame->index[node]) != 0) {
        sdk_rect(ground.point, ground.size, sdk_box_selection);
    } else if (sdk_hovered(node) != 0 && (frame->rows[node] & jui_row_answers) == 0) {
        sdk_rect(ground.point, ground.size, sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift);
    }
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(ground.point, ground.size, sdk_box_focus_ring);
    }
}

void jui_frame_selection_item(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    if ((frame->rows[node] & jui_row_line) != 0) {
        row_line(frame, node);
    }
    uint32_t container = jui_frame_selection_container(engine, node);
    if (container == jui_row_none) {
        return;
    }
    bool row = (frame->rows[node] & (jui_row_lead | jui_row_answers)) != 0;
    JuiRect ground = row ? jui_frame_ground(node, frame->point[node], frame->size[node]) : (JuiRect){frame->point[node], frame->size[node]};
    selection_box(node, container, ground);
}

void jui_frame_selection_announce(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t container = jui_frame_selection_container(engine, node);
    if (container == jui_row_none) {
        return;
    }
    JuiA11y *entry = context_a11y_entry(frame, node, false);
    if (entry == 0) {
        sdk_a11y(node, sdk_role_listitem, sdk_slot_count);
        entry = context_a11y_entry(frame, node, false);
    }
    if (entry != 0) {
        entry->role = sdk_role_listitem;
        entry->flags |= sdk_a11y_has_selected | (sdk_selected(container, frame->index[node]) != 0 ? sdk_a11y_selected : 0);
    }
}

static uint32_t ink_of(const JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->ink_count; i++) {
        if (frame->ink_node[i] == node) {
            return frame->ink_style[i];
        }
    }
    return sdk_style_body;
}

static uint32_t ink_kept_size(uint32_t kind, uint32_t ink) {
    if (kind == sdk_style_body) {
        return ink;
    }
    return kind == sdk_style_caption && ink == sdk_style_inverse ? sdk_style_badge : kind;
}

static bool step_ink(const JuiEngine *engine, uint32_t node, uint32_t style, uint32_t *out) {
    uint32_t ink = ink_of(&engine->frame, node);
    bool open = ink == sdk_style_borderless;
    bool toned = (style & sdk_text_tones) != 0;
    bool chosen = (open || toned) && jui_frame_selection_chosen(engine, node);
    if (open ? !toned && !chosen : ink != sdk_style_body) {
        *out = ink_kept_size(style & (sdk_text_masked - 1), ink) | (style & sdk_text_strong);
        return true;
    }
    if (chosen) {
        *out = (style & (sdk_text_masked - 1)) | (style & sdk_text_strong);
        return true;
    }
    return false;
}

uint32_t jui_frame_inked(const JuiEngine *engine, uint32_t node, uint32_t style) {
    const JuiFrame *frame = &engine->frame;
    uint32_t kind = style & (sdk_text_masked - 1);
    if (kind == sdk_style_badge || ((style & sdk_text_tones) == 0 && kind != sdk_style_body)) {
        return style;
    }
    uint32_t found = style;
    for (uint32_t depth = 0, current = node; depth < jui_frame_level_cap && current < frame->nodes; depth++) {
        if (step_ink(engine, current, style, &found)) {
            return found;
        }
        current = frame->parent[current] != current ? frame->parent[current] : frame->nodes;
    }
    return found;
}
