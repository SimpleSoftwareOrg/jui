#include "parts.h"

#include "core/components/basic/basic.h"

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

static bool lifted(const JuiFrame *frame, uint32_t node) {
    return jui_frame_overlay_of(frame, node) < jui_overlay_cap;
}

static bool open_height(const JuiFrame *frame, uint32_t node) {
    return sdk_height(frame->max[node]) == sdk_pack_mask && (lifted(frame, node) || lifted(frame, frame->parent[node]));
}

bool page_held(const JuiEngine *engine, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    if (lifted(frame, node)) {
        return open_height(frame, node);
    }
    while (node != 0 && passes_place(engine, frame->parent[node])) {
        node = frame->parent[node];
    }
    uint32_t parent = frame->parent[node];
    bool weighted = node != 0 && page_basic_kind(engine, parent) == jui_basic_column && sdk_number(node, sdk_slot_weight) > 0;
    return node == 0 || weighted || parts_is_dialog(engine, parent) || open_height(frame, node);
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
