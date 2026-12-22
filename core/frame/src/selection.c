#include "context.h"

#include <string.h>

enum {
    digit_cap = 10,
    decimal_base = 10,
    key_cap = 255,
    path_cap = 160,
    record_room = 64
};

static const uint8_t id_field[] = {'i', 'd'};
static const uint8_t digit_glyphs[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};

typedef struct {
    uint8_t bytes[key_cap];
    uint32_t length;
} KeyText;

typedef struct {
    uint32_t used;
    uint32_t count;
} Staged;

typedef struct {
    uint8_t bytes[path_cap];
    uint32_t base;
} KeyPath;

static KeyText key_text;
static KeyPath key_path;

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
        frame->refused++;
        return;
    }
    JuiSelectionMark *mark = &frame->selections[frame->selection_count];
    mark->node = node;
    mark->slot = slot;
    mark->flags = flags;
    frame->selection_count++;
}

static uint32_t item_list(const JuiEngine *engine, uint32_t node) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return jui_data_none;
    }
    return jui_data_find(&engine->data, engine->frame.context[node], path);
}

uint32_t jui_frame_selection_items(const JuiEngine *engine, uint32_t node) {
    uint32_t list = node < engine->frame.nodes ? item_list(engine, node) : jui_data_none;
    return list == jui_data_none ? 0 : jui_data_count(&engine->data, list);
}

static void keep_key(JuiBytes text) {
    key_text.length = text.length <= key_cap ? text.length : 0;
    if (key_text.length > 0) {
        memcpy(key_text.bytes, text.bytes, key_text.length);
    }
}

static void keep_index(uint32_t index) {
    uint8_t digits[digit_cap];
    uint32_t count = 0;
    do {
        digits[count] = digit_glyphs[index % decimal_base];
        index /= decimal_base;
        count++;
    } while (index > 0 && count < digit_cap);
    for (uint32_t i = 0; i < count; i++) {
        key_text.bytes[i] = digits[count - 1 - i];
    }
    key_text.length = count;
}

static bool scalar(JuiValue value) {
    return value.type == jui_type_string || value.type == jui_type_number || value.type == jui_type_bool;
}

static bool find_key(JuiEngine *engine, uint32_t list, uint32_t index) {
    uint32_t item = jui_data_item(&engine->data, list, index);
    JuiValue value = jui_expr_at(&engine->data, item);
    JuiBytes key = {id_field, sizeof id_field};
    value = value.type == jui_type_node ? jui_expr_key(&engine->expr, &engine->data, value, key) : value;
    uint32_t mark = engine->expr.scratch_used;
    JuiBytes text = {0, 0};
    bool found = scalar(value) && jui_expr_text(&engine->expr, value, &text) == jui_expr_ok && text.length > 0;
    if (found) {
        keep_key(text);
    } else {
        keep_index(index);
    }
    engine->expr.scratch_used = mark;
    return item != jui_data_none && key_text.length > 0;
}

static bool same_text(JuiBytes text) {
    return text.length == key_text.length && (text.length == 0 || memcmp(text.bytes, key_text.bytes, text.length) == 0);
}

static uint32_t position_of_key(uint32_t node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    JuiValue list = context_eval(node, slot);
    uint32_t count = jui_expr_length(&engine->data, list);
    for (uint32_t i = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        JuiValue item = jui_expr_item(&engine->expr, &engine->data, list, i);
        if (jui_expr_text(&engine->expr, item, &text) == jui_expr_ok && same_text(text)) {
            return i;
        }
    }
    return jui_row_none;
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
    uint32_t list = item_list(engine, node);
    if (list == jui_data_none || item >= jui_data_count(&engine->data, list) || !find_key(engine, list, item)) {
        return 0;
    }
    return position_of_key(node, mark->slot) != jui_row_none ? 1 : 0;
}

static void stage(Staged *staged, JuiBytes text) {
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
            JuiBytes text = {key_text.bytes, key_text.length};
            stage(staged, text);
        }
    }
}

static void stage_toggle(Staged *staged, uint32_t node, uint32_t slot) {
    JuiEngine *engine = context_engine();
    uint32_t found = position_of_key(node, slot);
    JuiValue list = context_eval(node, slot);
    uint32_t count = jui_expr_length(&engine->data, list);
    for (uint32_t i = 0; i < count; i++) {
        JuiBytes text = {0, 0};
        JuiValue item = jui_expr_item(&engine->expr, &engine->data, list, i);
        if (i != found && jui_expr_text(&engine->expr, item, &text) == jui_expr_ok) {
            stage(staged, text);
        }
    }
    if (found == jui_row_none) {
        JuiBytes text = {key_text.bytes, key_text.length};
        stage(staged, text);
    }
}

static bool path_open(uint32_t node, uint32_t slot) {
    JuiBytes base = {0, 0};
    if (!context_slot_path(node, slot, &base) || base.length + 1 + digit_cap > sizeof key_path.bytes) {
        return false;
    }
    memcpy(key_path.bytes, base.bytes, base.length);
    key_path.bytes[base.length] = '/';
    key_path.base = base.length + 1;
    return true;
}

static JuiBytes path_at(uint32_t index) {
    keep_index(index);
    memcpy(key_path.bytes + key_path.base, key_text.bytes, key_text.length);
    JuiBytes path = {key_path.bytes, key_path.base + key_text.length};
    return path;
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

static void write_staged(uint32_t node, const Staged *staged) {
    const uint8_t *payload = context_engine()->payload;
    LocalBatch batch;
    context_batch_open(&batch, node);
    batch.quiet = true;
    LocalValue array = {records_value_array, 0, {0, 0}};
    JuiBytes base = {key_path.bytes, key_path.base - 1};
    put_quiet(&batch, base, &array);
    for (uint32_t i = 0, offset = 0; i < staged->count; i++) {
        uint32_t length = 0;
        memcpy(&length, payload + offset, sizeof length);
        LocalValue text = {records_value_string, 0, {payload + offset + sizeof length, length}};
        put_quiet(&batch, path_at(i), &text);
        offset += sizeof length + length;
    }
    context_batch_apply(&batch);
}

static uint32_t clamp_index(uint32_t index, uint32_t count) {
    return index < count ? index : count - 1;
}

static void stage_item(Staged *staged, uint32_t node, uint32_t item, uint32_t how) {
    JuiEngine *engine = context_engine();
    uint32_t list = item_list(engine, node);
    uint32_t anchor = clamp_index(engine->focus.anchor, jui_data_count(&engine->data, list));
    if (how == sdk_select_toggle) {
        stage_toggle(staged, node, mark_of(node)->slot);
    } else if (how == sdk_select_range) {
        stage_range(staged, list, anchor < item ? anchor : item, anchor < item ? item : anchor);
    } else {
        stage_range(staged, list, item, item);
    }
}

static bool stage_gesture(Staged *staged, uint32_t node, uint32_t item, uint32_t how) {
    JuiEngine *engine = context_engine();
    uint32_t list = item_list(engine, node);
    uint32_t count = jui_data_count(&engine->data, list);
    if (how == sdk_select_all) {
        stage_range(staged, list, 0, count - 1);
    }
    if (how == sdk_select_all || how == sdk_select_none) {
        return true;
    }
    if (!find_key(engine, list, item)) {
        return false;
    }
    stage_item(staged, node, item, how);
    return true;
}

static uint32_t chosen_how(const JuiSelectionMark *mark, uint32_t how) {
    if ((mark->flags & sdk_selection_multiple) != 0 || how == sdk_select_none) {
        return how;
    }
    return sdk_select_only;
}

uint32_t sdk_select(SdkNode node, uint32_t item, uint32_t how) {
    const JuiSelectionMark *mark = mark_of(node);
    if (mark == 0 || !path_open(node, mark->slot)) {
        return 0;
    }
    JuiEngine *engine = context_engine();
    uint32_t chosen = chosen_how(mark, how);
    bool whole = chosen == sdk_select_all || chosen == sdk_select_none;
    Staged staged = {0, 0};
    if (jui_frame_selection_items(engine, node) == 0 || (!whole && item >= jui_frame_selection_items(engine, node)) ||
        !stage_gesture(&staged, node, item, chosen)) {
        return 0;
    }
    write_staged(node, &staged);
    engine->focus.anchor = chosen == sdk_select_only || chosen == sdk_select_toggle ? item : engine->focus.anchor;
    return 1;
}

uint32_t jui_frame_selection_container(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t parent = node < frame->nodes ? frame->parent[node] : jui_row_none;
    if (parent == jui_row_none || jui_frame_selection_of(frame, parent) == jui_row_none) {
        return jui_row_none;
    }
    return item_list(engine, parent) != jui_data_none ? parent : jui_row_none;
}

void jui_frame_selection_item(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t container = jui_frame_selection_container(engine, node);
    if (container == jui_row_none) {
        return;
    }
    sdk_focus(node, frame->point[node], frame->size[node]);
    sdk_hover_takes(node, 1);
    if (sdk_selected(container, frame->index[node]) != 0) {
        sdk_rect(frame->point[node], frame->size[node], sdk_box_selection);
    } else if (sdk_hovered(node) != 0) {
        sdk_rect(frame->point[node], frame->size[node], sdk_box_button_borderless | sdk_variant_hover << sdk_variant_shift);
    }
    if (sdk_focus_visible(node) != 0) {
        sdk_rect(frame->point[node], frame->size[node], sdk_box_focus_ring);
    }
}

static JuiA11y *entry_of(JuiFrame *frame, uint32_t node) {
    for (uint32_t i = frame->a11y_count; i > 0; i--) {
        if (frame->a11y[i - 1].node == node) {
            return &frame->a11y[i - 1];
        }
    }
    return 0;
}

void jui_frame_selection_announce(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t container = jui_frame_selection_container(engine, node);
    if (container == jui_row_none) {
        return;
    }
    if (entry_of(frame, node) == 0) {
        sdk_a11y(node, sdk_role_listitem, sdk_slot_count);
    }
    JuiA11y *entry = entry_of(frame, node);
    if (entry != 0) {
        entry->role = sdk_role_listitem;
        entry->flags |= sdk_a11y_has_selected | (sdk_selected(container, frame->index[node]) != 0 ? sdk_a11y_selected : 0);
    }
}
