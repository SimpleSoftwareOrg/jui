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

static void note_rows(JuiEngine *engine, uint32_t node) {
    uint32_t kind = page_basic_kind(engine, node);
    bool vertical = kind == jui_basic_column || (kind == jui_basic_list && sdk_number(node, jui_basic_list_direction) != list_across);
    uint32_t bit = (uint32_t)1 << (node % jui_frame_hidden_bits);
    uint32_t *word = &engine->frame.rows[node / jui_frame_hidden_bits];
    *word = vertical && sdk_number(node, jui_basic_column_rows) != 0 ? *word | bit : *word & ~bit;
}

static bool in_rows(const JuiFrame *frame, uint32_t node) {
    uint32_t parent = frame->parent[node];
    return parent != jui_row_none && frame->size[node] != 0 &&
           (frame->rows[parent / jui_frame_hidden_bits] >> (parent % jui_frame_hidden_bits) & 1) != 0;
}

static SdkSize enter_row(JuiEngine *engine, uint32_t parent, uint32_t node, SdkSize given) {
    JuiFrame *frame = &engine->frame;
    SdkPoint point = frame->point[node];
    uint32_t line = sdk_token(sdk_token_border_width);
    uint32_t top = sdk_top(point);
    if (top >= sdk_top(frame->point[parent]) + page_edge(engine, parent, false) + line) {
        uint32_t left = sdk_left(point) - frame->beside / list_across;
        sdk_rect(sdk_point(left, top - line), sdk_size(sdk_width(frame->size[node]) + frame->beside, line), sdk_box_divider);
    }
    if (page_basic_kind(engine, node) == jui_basic_button) {
        return given;
    }
    SdkSize own = parts_measure(engine, node, sdk_size(sdk_width(given), sdk_height(frame->max[node])));
    uint32_t height = parts_min(sdk_height(own), sdk_height(given));
    frame->point[node] = point + sdk_point(0, (sdk_height(given) - height) / list_across);
    frame->size[node] = sdk_size(sdk_width(given), height);
    return frame->size[node];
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
    note_rows(engine, node);
    if (!in_rows(frame, node)) {
        draw_part(engine, node, given);
    } else {
        SdkPoint row_point = frame->point[node];
        SdkSize row_size = frame->size[node];
        SdkSize inner = enter_row(engine, frame->parent[node], node, given);
        SdkPoint point = frame->point[node];
        SdkSize size = frame->size[node];
        draw_part(engine, node, inner);
        if (frame->point[node] == point && frame->size[node] == size) {
            frame->point[node] = row_point;
            frame->size[node] = row_size;
        }
    }
    jui_frame_missing(frame, node);
}
