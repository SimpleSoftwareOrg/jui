#include "parts.h"

#include "core/components/basic/basic.h"
#include "core/frame/panels.h"
#include "core/frame/window.h"

enum {
    list_across = 2,
    page_least = 4
};

uint32_t page_basic_kind(const JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    return jui_component_catalog(&engine->tables, row) == jui_catalog_basic ? jui_component_kind(&engine->tables, row) : jui_basic_kind_count;
}

bool page_list_along(const JuiEngine *engine, uint32_t node, bool across) {
    return page_basic_kind(engine, node) == jui_basic_list && (sdk_number(node, jui_basic_list_direction) == list_across) == across;
}

uint32_t page_edge(const JuiEngine *engine, uint32_t node, bool last) {
    const JuiFrame *frame = &engine->frame;
    bool page = node == 0 && (engine->viewport_record.device & records_device_window) != 0;
    if (!page || page_basic_kind(engine, node) != jui_basic_column) {
        return 0;
    }
    for (uint32_t i = 0; i < frame->count[node]; i++) {
        uint32_t child = frame->first[node] + (last ? frame->count[node] - 1 - i : i);
        if (frame->size[child] != 0 && jui_frame_overlay_of(frame, child) == jui_overlay_cap) {
            return (frame->again[child] & jui_round_edge) != 0 ? 0 : sdk_token(sdk_token_card_padding);
        }
    }
    return 0;
}

uint32_t page_edges(const JuiEngine *engine, uint32_t node) {
    return page_edge(engine, node, false) + page_edge(engine, node, true);
}

static bool passes_on(const JuiEngine *engine, uint32_t node) {
    uint32_t kind = page_basic_kind(engine, node);
    return kind == jui_basic_column || kind == jui_basic_tabs || (node == 0 && kind != jui_basic_kind_count) || page_list_along(engine, node, false);
}

uint32_t page_space(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    bool page = (engine->viewport_record.device & records_device_window) != 0;
    if (!page || (frame->again[node] & jui_round_edge) != 0 || passes_on(engine, node)) {
        return 0;
    }
    for (uint32_t outer = frame->parent[node]; outer != jui_row_none; outer = frame->parent[outer]) {
        if (!passes_on(engine, outer) || page_basic_kind(engine, outer) == jui_basic_card) {
            return 0;
        }
    }
    return sdk_token(sdk_token_card_padding) * list_across;
}

static bool passes_place(const JuiEngine *engine, uint32_t node) {
    return page_basic_kind(engine, node) == jui_basic_tabs || parts_says(engine, engine->frame.row[node], sdk_value_passes);
}

bool page_held(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t overlay = jui_frame_overlay_of(frame, node);
    if (overlay < jui_overlay_cap) {
        return frame->overlays[overlay].layer == sdk_overlay_anchored && !jui_frame_is_pane(frame, node);
    }
    while (node != 0 && passes_place(engine, frame->parent[node])) {
        node = frame->parent[node];
    }
    uint32_t parent = frame->parent[node];
    bool weighted = node != 0 && page_basic_kind(engine, parent) == jui_basic_column && sdk_number(node, sdk_slot_weight) > 0;
    return node == 0 || weighted || jui_frame_overlay_of(frame, parent) < jui_overlay_cap;
}

void page_free(JuiEngine *engine, uint32_t node, SdkSize max) {
    JuiFrame *frame = &engine->frame;
    if (sdk_height(max) == sdk_pack_mask || passes_place(engine, node) || !page_held(engine, node)) {
        return;
    }
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        if (sdk_height(frame->max[child]) == sdk_height(max) && jui_frame_overlay_of(frame, child) == jui_overlay_cap) {
            frame->max[child] = sdk_size(sdk_width(frame->max[child]), sdk_pack_mask);
        }
    }
}

SdkSize page_own(JuiEngine *engine, uint32_t node, SdkSize box) {
    if (passes_place(engine, node) || parts_says(engine, engine->frame.row[node], sdk_value_scrolls)) {
        return box;
    }
    JuiFrame *frame = &engine->frame;
    if (frame->own_node != node || frame->own_box != box) {
        frame->own_node = node;
        frame->own_box = box;
        frame->own_height = sdk_height(parts_measure(engine, node, box));
    }
    return frame->own_height < sdk_height(box) + page_least ? box : sdk_size(sdk_width(box), frame->own_height);
}

static bool has_rows(const JuiEngine *engine, uint32_t node) {
    uint32_t kind = page_basic_kind(engine, node);
    if (kind == jui_basic_column) {
        return sdk_number(node, jui_basic_column_rows) != 0;
    }
    return page_list_along(engine, node, false) && sdk_number(node, jui_basic_list_rows) != 0;
}

static bool row_before(const JuiFrame *frame, uint32_t parent, uint32_t node) {
    for (uint32_t prev = frame->first[parent]; prev < node; prev++) {
        if (frame->size[prev] != 0 && !jui_frame_hidden(frame, prev)) {
            return true;
        }
    }
    return false;
}

static void paint_row_line(const JuiEngine *engine, uint32_t parent, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    uint32_t line = sdk_token(sdk_token_border_width);
    uint32_t top = sdk_top(frame->point[node]);
    if (frame->size[node] != 0 && row_before(frame, parent, node) && top >= sdk_top(frame->point[parent]) + line) {
        uint32_t left = sdk_left(frame->point[node]) - frame->beside / list_across;
        uint32_t width = sdk_width(frame->size[node]) + frame->beside;
        sdk_rect(sdk_point(left, top - line), sdk_size(width, line), sdk_box_divider);
    }
}

static uint32_t row_align(SdkNode parent) {
    int32_t value = sdk_number(parent, jui_basic_stack_align);
    return value > 0 && value <= sdk_stack_field_mask ? (uint32_t)value - 1 : sdk_align_stretch;
}

static uint32_t aligned_left(uint32_t align, uint32_t spare) {
    return align == sdk_align_center ? spare / list_across : (align == sdk_align_end ? spare : 0);
}

static SdkSize inset_row_child(JuiEngine *engine, uint32_t parent, uint32_t node, SdkSize given) {
    JuiFrame *frame = &engine->frame;
    uint32_t raw_width = sdk_width(frame->flow[node]);
    uint32_t width = parts_min(raw_width - parts_min(frame->beside, raw_width), sdk_width(given));
    uint32_t height = parts_min(sdk_height(frame->flow[node]), sdk_height(given));
    uint32_t align = row_align(parent);
    uint32_t across = align == sdk_align_stretch ? sdk_width(given) : width;
    uint32_t spare = sdk_width(given) > across ? sdk_width(given) - across : 0;
    uint32_t top = sdk_height(given) > height ? (sdk_height(given) - height) / list_across : 0;
    frame->point[node] += sdk_point(aligned_left(align, spare), top);
    frame->size[node] = sdk_size(across, height);
    return frame->size[node];
}

static void save_row_sizes(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    for (uint32_t child = frame->first[node]; has_rows(engine, node) && child < frame->first[node] + frame->count[node]; child++) {
        frame->flow[child] = frame->size[child];
    }
}

static void draw_part(JuiEngine *engine, uint32_t node, SdkSize given) {
    const JuiFrame *frame = &engine->frame;
    if (!parts_paint(engine, node, frame->point[node] + sdk_point(0, page_edge(engine, node, false)), given)) {
        sdk_rect(frame->point[node], frame->size[node], sdk_box_placeholder);
        sdk_a11y(node, sdk_role_group, sdk_slot_count);
        sdk_a11y_state(node, sdk_a11y_busy, sdk_slot_count);
    }
}

void page_paint(JuiEngine *engine, uint32_t node, SdkSize given) {
    JuiFrame *frame = &engine->frame;
    uint32_t parent = frame->parent[node];
    bool in_rows = parent != jui_row_none && has_rows(engine, parent);
    if (in_rows) {
        paint_row_line(engine, parent, node);
    }
    bool inset = in_rows && frame->size[node] != 0 && page_basic_kind(engine, node) != jui_basic_button;
    SdkPoint old_point = frame->point[node];
    SdkSize old_size = frame->size[node];
    given = inset ? inset_row_child(engine, parent, node, given) : given;
    save_row_sizes(engine, node);
    draw_part(engine, node, given);
    if (inset) {
        frame->point[node] = old_point;
        frame->size[node] = old_size;
    }
    jui_frame_missing(frame, node);
}
