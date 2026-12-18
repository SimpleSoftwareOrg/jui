#include "parts.h"

static const uint8_t root_identifier[] = "root";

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
    frame->first[node] = 0;
    frame->count[node] = 0;
    clear_geometry(frame, node);
    frame->depth[node] = parent == jui_row_none ? 0 : frame->depth[parent] + 1;
    frame->nodes++;
    return node;
}

static void add_listed(JuiEngine *engine, uint32_t node, JuiBytes children) {
    uint32_t surface = engine->surface;
    uint32_t offset = 0;
    JuiBytes identifier = {0, 0};
    while (jui_children_next(children, &offset, &identifier)) {
        uint32_t row = jui_component_find(&engine->tables, surface, identifier);
        if (row != jui_row_none) {
            add_node(&engine->frame, row, engine->frame.context[node], node);
        }
    }
}

static uint32_t first_visible(const JuiEngine *engine, uint32_t row, uint32_t count) {
    uint32_t extent = jui_component_extent(&engine->tables, row);
    uint32_t first = extent > 0 ? jui_component_state(&engine->tables, row) / extent : 0;
    return count > 0 && first >= count ? count - 1 : first;
}

static void add_template(JuiEngine *engine, uint32_t node, JuiBytes template_id, JuiBytes path) {
    JuiFrame *frame = &engine->frame;
    uint32_t row = jui_component_find(&engine->tables, engine->surface, template_id);
    uint32_t list = jui_data_find(&engine->data, frame->context[node], path);
    uint32_t count = jui_data_count(&engine->data, list);
    uint32_t first = first_visible(engine, frame->row[node], count);
    uint32_t end = parts_min(count, first + jui_list_window);
    for (uint32_t index = first; index < end && row != jui_row_none; index++) {
        uint32_t child = add_node(frame, row, jui_data_item(&engine->data, list, index), node);
        if (child != jui_row_none) {
            frame->item[child] = index;
        }
    }
}

static void expand(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    JuiBytes children = jui_component_children(&engine->tables, frame->row[node]);
    JuiBytes template_id = {0, 0};
    JuiBytes path = {0, 0};
    frame->first[node] = frame->nodes;
    if (frame->depth[node] + 1 >= jui_frame_level_cap) {
        return;
    }
    if (jui_children_template(children, &template_id, &path)) {
        add_template(engine, node, template_id, path);
    } else {
        add_listed(engine, node, children);
    }
    frame->count[node] = frame->nodes - frame->first[node];
}

static void reset_frame(JuiFrame *frame) {
    frame->nodes = 0;
    frame->draw_count = 0;
    frame->text_used = 0;
    frame->clip_count = 0;
    frame->target_count = 0;
    frame->a11y_count = 0;
    frame->refused = 0;
    frame->current = 0;
}

void build_frame(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    JuiBytes root = {root_identifier, sizeof root_identifier - 1};
    reset_frame(frame);
    uint32_t row = jui_component_find(&engine->tables, engine->surface, root);
    if (row == jui_row_none) {
        return;
    }
    add_node(frame, row, jui_data_root(&engine->data, engine->surface), jui_row_none);
    for (uint32_t node = 0; node < frame->nodes; node++) {
        expand(engine, node);
    }
}
