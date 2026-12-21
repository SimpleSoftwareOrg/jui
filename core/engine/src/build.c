#include "parts.h"

#include <string.h>

#include "core/components/basic/basic.h"

enum {
    item_mix = 0x01000193
};

static void clear_geometry(JuiFrame *frame, uint32_t node) {
    frame->max[node] = 0;
    frame->size[node] = 0;
    frame->point[node] = 0;
    frame->clip[node] = 0;
    frame->inner[node] = 0;
    frame->shift[node] = 0;
}

static uint32_t add_node(JuiFrame *frame, uint32_t row, uint32_t context, uint32_t parent) {
    uint32_t node = frame->nodes;
    if (node >= jui_frame_node_cap) {
        frame->refused++;
        return jui_row_none;
    }
    frame->row[node] = row;
    frame->context[node] = context;
    frame->parent[node] = parent;
    frame->item[node] = jui_row_none;
    frame->index[node] = jui_row_none;
    frame->first[node] = 0;
    frame->count[node] = 0;
    clear_geometry(frame, node);
    frame->depth[node] = parent == jui_row_none ? 0 : frame->depth[parent] + 1;
    frame->nodes++;
    return node;
}

static uint32_t listed_row(const JuiEngine *engine, JuiBytes children, uint32_t index) {
    uint32_t slot = 0;
    if (!jui_children_at(children, index, &slot)) {
        return jui_row_none;
    }
    uint32_t row = jui_component_row(&engine->tables, slot);
    return row != jui_row_none && jui_component_surface(&engine->tables, row) == engine->surface ? row : jui_row_none;
}

static uint32_t skipped_rows(const JuiEngine *engine, JuiBytes children, uint32_t offset, uint32_t *passed) {
    uint32_t skipped = 0;
    uint32_t count = jui_children_count(children);
    while (skipped + 1 < count) {
        uint32_t row = listed_row(engine, children, skipped);
        uint32_t extent = row != jui_row_none ? jui_component_extent(&engine->tables, row) : 0;
        if (extent == 0 || *passed + extent > offset) {
            break;
        }
        *passed += extent;
        skipped++;
    }
    return skipped;
}

static uint32_t scrolled_past(JuiEngine *engine, uint32_t node, JuiBytes children) {
    uint32_t list = engine->frame.row[node];
    if (jui_component_kind(&engine->tables, list) != jui_basic_list) {
        return 0;
    }
    uint32_t passed = 0;
    uint32_t skipped = skipped_rows(engine, children, jui_component_state(&engine->tables, list), &passed);
    engine->frame.shift[node] = passed;
    return skipped;
}

static void add_listed(JuiEngine *engine, uint32_t node, JuiBytes children) {
    uint32_t count = jui_children_count(children);
    for (uint32_t i = scrolled_past(engine, node, children); i < count; i++) {
        uint32_t row = listed_row(engine, children, i);
        uint32_t child = row != jui_row_none ? add_node(&engine->frame, row, engine->frame.context[node], node) : jui_row_none;
        if (child != jui_row_none) {
            engine->frame.item[child] = engine->frame.item[node];
            engine->frame.index[child] = engine->frame.index[node];
        }
    }
}

static uint32_t first_visible(JuiEngine *engine, uint32_t node, uint32_t item, uint32_t count) {
    uint32_t list = engine->frame.row[node];
    uint32_t extent = item != jui_row_none ? jui_component_extent(&engine->tables, item) : 0;
    uint32_t first = extent > 0 ? jui_component_state(&engine->tables, list) / extent : 0;
    first = count > 0 && first >= count ? count - 1 : first;
    bool listed = jui_component_kind(&engine->tables, list) == jui_basic_list;
    engine->frame.shift[node] = listed ? first * extent : 0;
    return first;
}

uint32_t parts_list_more(const JuiEngine *engine, uint32_t node) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return 0;
    }
    uint32_t list = jui_data_find(&engine->data, engine->frame.context[node], path);
    uint32_t extent = jui_component_extent(&engine->tables, jui_component_row(&engine->tables, template_slot));
    uint32_t first = extent > 0 ? engine->frame.shift[node] / extent : 0;
    return first + engine->frame.count[node] < jui_data_count(&engine->data, list) ? extent : 0;
}

uint32_t parts_item_key(uint32_t outer, uint32_t index) {
    if (outer == jui_row_none) {
        return index;
    }
    uint32_t key = (outer + 1) * item_mix + index;
    return key == jui_row_none ? 0 : key;
}

static void add_template(JuiEngine *engine, uint32_t node, uint32_t template_slot, JuiBytes path) {
    JuiFrame *frame = &engine->frame;
    uint32_t row = jui_component_row(&engine->tables, template_slot);
    uint32_t list = jui_data_find(&engine->data, frame->context[node], path);
    uint32_t count = jui_data_count(&engine->data, list);
    uint32_t first = first_visible(engine, node, row, count);
    uint32_t end = parts_min(count, first + jui_list_window);
    for (uint32_t index = first; index < end && row != jui_row_none; index++) {
        uint32_t child = add_node(frame, row, jui_data_item(&engine->data, list, index), node);
        if (child != jui_row_none) {
            frame->item[child] = parts_item_key(frame->item[node], index);
            frame->index[child] = index;
        }
    }
}

static void expand(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    JuiBytes children = jui_component_field(&engine->tables, frame->row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    frame->first[node] = frame->nodes;
    if (diagnose_node(engine, node) || frame->depth[node] + 1 >= jui_frame_level_cap) {
        return;
    }
    if (jui_children_template(children, &template_slot, &path)) {
        add_template(engine, node, template_slot, path);
    } else {
        add_listed(engine, node, children);
    }
    frame->count[node] = frame->nodes - frame->first[node];
}

static void reset_inputs(JuiFrame *frame) {
    frame->drag_areas.count = 0;
    frame->editor_node = jui_row_none;
    frame->editor_mark_count = 0;
    memset(frame->masked, 0, sizeof frame->masked);
    memset(&frame->caret_rect, 0, sizeof frame->caret_rect);
    frame->selection_count = 0;
    frame->shortcut_count = 0;
    frame->escape_node = jui_row_none;
    frame->overlay_wanted = false;
}

static void reset_marks(JuiFrame *frame) {
    memset(frame->hidden, 0, sizeof frame->hidden);
    memset(frame->unmounted, 0, sizeof frame->unmounted);
    memset(&frame->marks, 0, sizeof frame->marks);
}

static void reset_semantics(JuiFrame *frame) {
    frame->a11y_count = 0;
    frame->a11y_rows.count = 0;
    frame->description_count = 0;
}

static void reset_frame(JuiFrame *frame) {
    frame->nodes = 0;
    frame->draw_count = 0;
    frame->point_count = 0;
    frame->text_used = 0;
    frame->clip_count = 0;
    frame->target_count = 0;
    reset_semantics(frame);
    frame->scroll_count = 0;
    reset_marks(frame);
    frame->ink_count = 0;
    frame->overlay_count = 0;
    frame->modal_first = jui_row_none;
    frame->scope_mark_count = 0;
    frame->refused = 0;
    frame->current = 0;
    frame->shift_node = jui_row_none;
    reset_inputs(frame);
}

void build_frame(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    reset_frame(frame);
    frame->refused = engine->item_states.dropped;
    uint32_t row = jui_surface_root(&engine->tables, engine->surface);
    if (row == jui_row_none) {
        return;
    }
    add_node(frame, row, jui_data_root(&engine->data, engine->surface), jui_row_none);
    for (uint32_t node = 0; node < frame->nodes; node++) {
        expand(engine, node);
    }
}
