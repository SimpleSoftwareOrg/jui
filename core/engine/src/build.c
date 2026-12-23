#include "item_keys.h"
#include "parts.h"

#include <string.h>

#include "core/components/basic/basic.h"

enum {
    held_rows = 32,
    held_least = 2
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
        frame->crowded = true;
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

bool parts_is_list(const JuiEngine *engine, uint32_t row) {
    return jui_component_catalog(&engine->tables, row) == jui_catalog_basic && jui_component_kind(&engine->tables, row) == jui_basic_list;
}

static uint32_t scrolled_past(JuiEngine *engine, uint32_t node, JuiBytes children) {
    uint32_t list = engine->frame.row[node];
    if (!parts_is_list(engine, list)) {
        return 0;
    }
    uint32_t passed = 0;
    uint32_t skipped = skipped_rows(engine, children, jui_frame_scrolled(engine, node), &passed);
    engine->frame.shift[node] = passed;
    return skipped;
}

static uint32_t first_visible(JuiEngine *engine, uint32_t node, uint32_t item, uint32_t count) {
    uint32_t list = engine->frame.row[node];
    uint32_t extent = item != jui_row_none ? jui_component_extent(&engine->tables, item) : 0;
    uint32_t first = extent > 0 ? jui_frame_scrolled(engine, node) / extent : 0;
    first = count > 0 && first >= count ? count - 1 : first;
    bool listed = parts_is_list(engine, list);
    engine->frame.shift[node] = listed ? first * extent : 0;
    return first;
}

uint32_t parts_list_count(const JuiEngine *engine, uint32_t node) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return jui_children_count(children);
    }
    return jui_data_count(&engine->data, jui_data_find(&engine->data, engine->frame.context[node], path));
}

uint32_t parts_list_more(const JuiEngine *engine, uint32_t node) {
    JuiBytes children = jui_component_field(&engine->tables, engine->frame.row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (!jui_children_template(children, &template_slot, &path)) {
        return 0;
    }
    uint32_t extent = jui_component_extent(&engine->tables, jui_component_row(&engine->tables, template_slot));
    uint32_t first = extent > 0 ? engine->frame.shift[node] / extent : 0;
    return first + engine->frame.count[node] < parts_list_count(engine, node) ? extent : 0;
}

static bool pushed(uint32_t *rows, uint32_t *count, uint32_t row) {
    if (row == jui_row_none || *count >= held_rows) {
        return false;
    }
    rows[*count] = row;
    *count += 1;
    return true;
}

static void push_children(const JuiEngine *engine, uint32_t row, uint32_t *rows, uint32_t *count) {
    JuiBytes children = jui_component_field(&engine->tables, row, jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (jui_children_template(children, &template_slot, &path)) {
        return;
    }
    uint32_t slot = 0;
    for (uint32_t i = 0; jui_children_at(children, i, &slot); i++) {
        (void)pushed(rows, count, jui_component_row(&engine->tables, slot));
    }
}

static bool holds_focus(const JuiEngine *engine, uint32_t row) {
    uint32_t rows[held_rows];
    uint32_t count = 0;
    (void)pushed(rows, &count, row);
    for (uint32_t seen = 0; seen < count; seen++) {
        if (rows[seen] == engine->focus.row) {
            return true;
        }
        push_children(engine, rows[seen], rows, &count);
    }
    return false;
}

static void add_listed_child(JuiEngine *engine, uint32_t node, uint32_t row) {
    uint32_t child = row != jui_row_none ? add_node(&engine->frame, row, engine->frame.context[node], node) : jui_row_none;
    if (child != jui_row_none) {
        engine->frame.item[child] = engine->frame.item[node];
        engine->frame.index[child] = engine->frame.index[node];
    }
}

static uint32_t held_listed(const JuiEngine *engine, uint32_t node, JuiBytes children, uint32_t skipped) {
    if (engine->focus.item != engine->frame.item[node]) {
        return jui_row_none;
    }
    for (uint32_t i = 0; i < skipped; i++) {
        uint32_t row = listed_row(engine, children, i);
        if (row != jui_row_none && holds_focus(engine, row)) {
            return row;
        }
    }
    return jui_row_none;
}

static void add_listed(JuiEngine *engine, uint32_t node, JuiBytes children) {
    uint32_t count = jui_children_count(children);
    uint32_t skipped = scrolled_past(engine, node, children);
    uint32_t held = held_listed(engine, node, children, skipped);
    if (held != jui_row_none) {
        add_listed_child(engine, node, held);
        engine->frame.shift[node] -= jui_component_extent(&engine->tables, held);
    }
    for (uint32_t i = skipped; i < count; i++) {
        add_listed_child(engine, node, listed_row(engine, children, i));
    }
}

typedef struct {
    uint32_t index;
    uint32_t key;
} Item;

static void add_item(JuiEngine *engine, uint32_t node, const ItemSource *source, Item item) {
    JuiFrame *frame = &engine->frame;
    uint32_t child = add_node(frame, source->row, jui_data_item(&engine->data, source->list, item.index), node);
    if (child == jui_row_none) {
        return;
    }
    frame->item[child] = item.key;
    frame->index[child] = item.index;
    if (item.key == engine->focus.item) {
        engine->focus.list = source->base;
        engine->focus.index = item.index;
    }
}

static uint32_t window_end(JuiEngine *engine, uint32_t node, const ItemSource *source, uint32_t first) {
    uint32_t wanted = parts_min(source->count - first, jui_list_window);
    return first + crowd_items(engine, node, wanted, jui_component_extent(&engine->tables, source->row));
}

static void add_items(JuiEngine *engine, uint32_t node, const ItemSource *source, ItemWindow window) {
    item_window(engine, source, &window);
    for (uint32_t index = window.first; index < window.end; index++) {
        add_item(engine, node, source, (Item){index, window.key[index - window.first]});
    }
}

static void add_template(JuiEngine *engine, uint32_t node, uint32_t template_slot, JuiBytes path) {
    ItemSource source = item_source(engine, node, template_slot, path);
    if (source.row == jui_row_none) {
        return;
    }
    uint32_t first = first_visible(engine, node, source.row, source.count);
    bool own = engine->focus.item != jui_row_none && holds_focus(engine, source.row);
    uint32_t held = own ? item_focused(engine, &source) : jui_row_none;
    Item focused = {held, engine->focus.item};
    if (held != jui_row_none && held < first) {
        add_item(engine, node, &source, focused);
        engine->frame.shift[node] -= jui_component_extent(&engine->tables, source.row);
    }
    uint32_t end = window_end(engine, node, &source, first);
    ItemWindow window = {.first = first, .end = end};
    add_items(engine, node, &source, window);
    if (held != jui_row_none && held >= end) {
        add_item(engine, node, &source, focused);
    }
}

static uint32_t listed_position(const JuiEngine *engine, JuiBytes children, uint32_t row) {
    uint32_t count = jui_children_count(children);
    for (uint32_t i = 0; i < count; i++) {
        if (listed_row(engine, children, i) == row) {
            return i;
        }
    }
    return jui_row_none;
}

uint32_t parts_list_position(const JuiEngine *engine, uint32_t child) {
    const JuiFrame *frame = &engine->frame;
    JuiBytes children = jui_component_field(&engine->tables, frame->row[frame->parent[child]], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    bool templated = jui_children_template(children, &template_slot, &path);
    return templated ? frame->index[child] : listed_position(engine, children, frame->row[child]);
}

uint32_t parts_list_offset(const JuiEngine *engine, uint32_t child, uint32_t position) {
    const JuiFrame *frame = &engine->frame;
    JuiBytes children = jui_component_field(&engine->tables, frame->row[frame->parent[child]], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    if (jui_children_template(children, &template_slot, &path)) {
        return position * jui_component_extent(&engine->tables, frame->row[child]);
    }
    uint32_t offset = 0;
    for (uint32_t i = 0; i < position; i++) {
        uint32_t row = listed_row(engine, children, i);
        offset += row != jui_row_none ? jui_component_extent(&engine->tables, row) : 0;
    }
    return offset;
}

static bool listed_held(const JuiEngine *engine, uint32_t node, JuiBytes children) {
    const JuiFrame *frame = &engine->frame;
    uint32_t first = listed_position(engine, children, frame->row[frame->first[node]]);
    uint32_t second = listed_position(engine, children, frame->row[frame->first[node] + 1]);
    return second != first + 1;
}

uint32_t parts_list_held(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    JuiBytes children = jui_component_field(&engine->tables, frame->row[node], jui_field_children);
    uint32_t template_slot = 0;
    JuiBytes path = {0, 0};
    uint32_t count = frame->count[node];
    uint32_t first = frame->first[node];
    if (count < held_least) {
        return jui_row_none;
    }
    if (!jui_children_template(children, &template_slot, &path)) {
        return listed_held(engine, node, children) ? first : jui_row_none;
    }
    if (frame->index[first + 1] != frame->index[first] + 1) {
        return first;
    }
    uint32_t last = first + count - 1;
    return frame->index[last] != frame->index[last - 1] + 1 ? last : jui_row_none;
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
    frame->editor_flags = 0;
    memset(frame->masked, 0, sizeof frame->masked);
    memset(frame->text_editors, 0, sizeof frame->text_editors);
    memset(&frame->caret_rect, 0, sizeof frame->caret_rect);
    frame->selection_count = 0;
    frame->shortcut_count = 0;
    frame->escape_node = jui_row_none;
    frame->overlay_wanted = false;
}

static void reset_marks(JuiFrame *frame) {
    memset(frame->hidden, 0, sizeof frame->hidden);
    memset(frame->unmounted, 0, sizeof frame->unmounted);
    memset(frame->left_out, 0, sizeof frame->left_out);
    memset(&frame->marks, 0, sizeof frame->marks);
}

static void reset_semantics(JuiFrame *frame) {
    frame->a11y_count = 0;
    frame->a11y_rows.count = 0;
    frame->description_count = 0;
    frame->unread = 0;
    frame->applied = false;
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
    frame->crowded = false;
    frame->current = 0;
    frame->shift_node = jui_row_none;
    reset_inputs(frame);
}

bool build_nodes(JuiEngine *engine, bool only_if_it_fits) {
    JuiFrame *frame = &engine->frame;
    reset_frame(frame);
    frame->refused = engine->item_states.dropped;
    uint32_t row = jui_surface_root(&engine->tables, engine->surface);
    if (row == jui_row_none) {
        return true;
    }
    add_node(frame, row, jui_data_root(&engine->data, engine->surface), jui_row_none);
    for (uint32_t node = 0; node < frame->nodes && !(only_if_it_fits && frame->crowded); node++) {
        expand(engine, node);
    }
    return !frame->crowded;
}
