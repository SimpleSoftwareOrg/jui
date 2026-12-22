#include "parts.h"

#include "core/components/basic/basic.h"

enum {
    list_across = 2
};

static void list_scroll(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    bool basic = jui_component_catalog(&engine->tables, frame->row[node]) == jui_catalog_basic;
    if (!basic || jui_component_kind(&engine->tables, frame->row[node]) != jui_basic_list || jui_frame_scroll_of(frame, node) != 0) {
        return;
    }
    JuiRect rect = {frame->point[node], frame->size[node]};
    uint32_t axis = sdk_number(node, jui_basic_list_direction) == list_across ? sdk_axis_horizontal : sdk_axis_vertical;
    jui_frame_scroll_register(engine, node, rect, axis);
}

static bool root_scrolls(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t kind = jui_component_kind(&engine->tables, frame->row[0]);
    bool basic = jui_component_catalog(&engine->tables, frame->row[0]) == jui_catalog_basic;
    bool layout = kind == jui_basic_column || kind == jui_basic_row || kind == jui_basic_card;
    return basic && layout && !jui_frame_hidden(frame, 0);
}

static void root_size(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    frame->size[0] = engine->viewport;
    if (!root_scrolls(engine)) {
        return;
    }
    frame->current = 0;
    SdkSize tall = sdk_size(sdk_width(engine->viewport), sdk_pack_mask);
    uint32_t natural = sdk_height(parts_measure(engine, 0, tall));
    if (natural > sdk_height(engine->viewport)) {
        frame->size[0] = sdk_size(sdk_width(engine->viewport), natural);
    }
}

static void root_scroll(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    if (node != 0 || sdk_height(frame->size[0]) <= sdk_height(engine->viewport)) {
        return;
    }
    JuiRect rect = {sdk_point(0, 0), engine->viewport};
    jui_frame_scroll_register(engine, 0, rect, sdk_axis_vertical);
}

static bool basic_row(const JuiEngine *engine, uint32_t node) {
    uint32_t row = engine->frame.row[node];
    bool basic = jui_component_catalog(&engine->tables, row) == jui_catalog_basic;
    return basic && jui_component_kind(&engine->tables, row) == jui_basic_row;
}

static uint32_t row_content(const JuiFrame *frame, uint32_t node) {
    uint32_t start = sdk_left(frame->point[node]);
    uint32_t end = start;
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        uint32_t reach = sdk_left(frame->point[child]) + sdk_width(frame->size[child]);
        bool flowed = !jui_frame_hidden(frame, child) && jui_frame_overlay_of(frame, child) == jui_overlay_cap;
        end = flowed && reach > end ? reach : end;
    }
    return end - start;
}

static void row_scroll(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    if (!basic_row(engine, node) || jui_frame_scroll_of(frame, node) != 0) {
        return;
    }
    uint32_t content = row_content(frame, node);
    JuiRect rect = {frame->point[node], frame->size[node]};
    if (content <= sdk_width(rect.size)) {
        return;
    }
    frame->size[node] = sdk_size(content, sdk_height(rect.size));
    sdk_clip(node, rect.point, rect.size);
    jui_frame_scroll_register(engine, node, rect, sdk_axis_horizontal);
}

static void default_constraints(JuiFrame *frame, uint32_t node) {
    for (uint32_t i = 0; i < frame->count[node]; i++) {
        frame->max[frame->first[node] + i] = frame->max[node];
    }
}

static bool hidden_now(JuiFrame *frame, uint32_t node) {
    uint32_t parent = frame->parent[node];
    if (parent != jui_row_none && jui_frame_hidden(frame, parent)) {
        jui_frame_hide(frame, node);
    }
    return jui_frame_hidden(frame, node);
}

static void hide_unbound(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    for (uint32_t i = 0; i < frame->count[node] && parts_unbound(engine, node); i++) {
        jui_frame_hide(frame, frame->first[node] + i);
    }
}

static void constrain_pass(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
#ifdef JUI_FRAME_COST
    uint64_t constrain_started = frame_cost_now();
#endif
    for (uint32_t node = 0; node < frame->nodes; node++) {
        default_constraints(frame, node);
        frame->current = node;
        if (!hidden_now(frame, node)) {
            parts_constrain(engine, node, frame->max[node]);
            hide_unbound(engine, node);
        }
    }
#ifdef JUI_FRAME_COST
    jui_frame_cost_state()->constrain_ns += frame_cost_now() - constrain_started;
#endif
}

static SdkSize clamped(SdkSize size, SdkSize max) {
    return sdk_size(parts_min(sdk_width(size), sdk_width(max)), parts_min(sdk_height(size), sdk_height(max)));
}

static void measure_pass(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
#ifdef JUI_FRAME_COST
    uint64_t measure_started = frame_cost_now();
#endif
    for (uint32_t node = frame->nodes; node > 0; node--) {
        bool hidden = jui_frame_hidden(frame, node - 1);
        frame->size[node - 1] = hidden ? 0 : clamped(parts_measure(engine, node - 1, frame->max[node - 1]), frame->max[node - 1]);
    }
#ifdef JUI_FRAME_COST
    jui_frame_cost_state()->measure_ns += frame_cost_now() - measure_started;
#endif
}

static bool docked_below(const JuiFrame *frame, const JuiOverlay *lifted, uint32_t height) {
    uint32_t top = sdk_top(lifted->box.point);
    bool shown = lifted->layer == sdk_overlay_modal && lifted->boxed != 0 && !jui_frame_hidden(frame, lifted->node);
    return shown && top > 0 && top + sdk_height(lifted->box.size) >= height;
}

static SdkSize toast_room(const JuiEngine *engine) {
    const JuiFrame *frame = &engine->frame;
    uint32_t height = sdk_height(engine->viewport);
    uint32_t bottom = height;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        uint32_t top = sdk_top(frame->overlays[i].box.point);
        bottom = docked_below(frame, &frame->overlays[i], height) && top < bottom ? top : bottom;
    }
    return sdk_size(sdk_width(engine->viewport), bottom);
}

static void lift(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t overlay = jui_frame_overlay_of(frame, node);
    if (overlay < jui_overlay_cap && frame->overlays[overlay].placed == 0) {
        frame->point[node] = 0;
        frame->size[node] = frame->overlays[overlay].layer == sdk_overlay_toast ? toast_room(engine) : engine->viewport;
    }
}

static void after_paint(JuiEngine *engine, uint32_t node) {
    jui_frame_selection_announce(engine, node);
    list_scroll(engine, node);
    root_scroll(engine, node);
    row_scroll(engine, node);
    collection_register(engine, node);
    shortcut_register(engine, node);
    jui_frame_hint(engine, node);
    jui_frame_accessibility(engine, node);
}

static void paint_node(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t parent = frame->parent[node];
    bool root = parent == jui_row_none || jui_frame_overlay_of(frame, node) < jui_overlay_cap;
    lift(engine, node);
    frame->clip[node] = root ? 0 : frame->inner[parent];
    frame->inner[node] = frame->clip[node];
    frame->current = node;
    if (hidden_now(frame, node)) {
        return;
    }
    jui_frame_selection_item(engine, node);
    if (!parts_paint(engine, node, frame->point[node], frame->size[node])) {
        sdk_rect(frame->point[node], frame->size[node], sdk_box_placeholder);
        sdk_a11y(node, sdk_role_group, sdk_slot_count);
        sdk_a11y_state(node, sdk_a11y_busy, sdk_slot_count);
    }
    after_paint(engine, node);
}

static void paint_layer(JuiEngine *engine, uint32_t overlay) {
    JuiFrame *frame = &engine->frame;
#ifdef JUI_FRAME_COST
    uint64_t paint_started = frame_cost_now();
#endif
    for (uint32_t node = 0; node < frame->nodes; node++) {
        if (jui_frame_owner(frame, node) == overlay) {
            paint_node(engine, node);
        }
    }
#ifdef JUI_FRAME_COST
    jui_frame_cost_state()->paint_ns += frame_cost_now() - paint_started;
#endif
}

void passes_run(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    if (frame->nodes == 0) {
        return;
    }
    frame->max[0] = engine->viewport;
    constrain_pass(engine);
    measure_pass(engine);
    frame->point[0] = 0;
    root_size(engine);
    overlays_open(engine);
    paint_layer(engine, jui_overlay_cap);
    uint32_t order[jui_overlay_cap];
    uint32_t count = overlays_order(engine, order);
    for (uint32_t i = 0; i < count; i++) {
        overlays_scrim(engine, order[i], !overlays_modal_above(engine, order, i + 1, count));
        jui_frame_overlay_panel(engine, order[i]);
        paint_layer(engine, order[i]);
    }
}
