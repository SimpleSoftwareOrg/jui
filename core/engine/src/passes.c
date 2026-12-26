#include "parts.h"

#include "core/frame/window.h"

#include "core/components/basic/basic.h"

#include <string.h>

enum { list_across = 2, sure_screens = 2 };

static void list_scroll(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    if (page_basic_kind(engine, node) != jui_basic_list || jui_frame_scroll_of(frame, node) != 0) {
        return;
    }
    JuiRect rect = {frame->point[node], frame->size[node]};
    uint32_t axis = sdk_number(node, jui_basic_list_direction) == list_across ? sdk_axis_horizontal : sdk_axis_vertical;
    anchor_register(engine, node, rect, axis);
}

static bool given_height(const JuiEngine *engine, uint32_t node) {
    uint32_t kind = page_basic_kind(engine, node);
    return (kind == jui_basic_column || kind == jui_basic_row || kind == jui_basic_card) && page_held(engine, node);
}

static bool scrolls_itself(const JuiFrame *frame, uint32_t child) {
    return sdk_height(frame->max[child]) < sdk_pack_mask && jui_frame_overlay_of(frame, child) == jui_overlay_cap;
}

static uint32_t natural_height(JuiEngine *engine, uint32_t node) {
    return sdk_height(parts_measure(engine, node, sdk_size(sdk_width(engine->frame.size[node]), sdk_pack_mask)));
}

static uint32_t room_height(const JuiEngine *engine, uint32_t node) {
    uint32_t floor = sdk_token(sdk_token_control_height) * jui_weight_floor;
    uint32_t height = sdk_height(engine->frame.size[node]);
    return height > floor ? height : floor;
}

static uint32_t least_height(const JuiEngine *engine, uint32_t node) {
    return page_basic_kind(engine, node) == jui_basic_column ? room_height(engine, node) : sdk_token(sdk_token_control_height) * jui_weight_floor;
}

static uint32_t lowered_height(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t height = sdk_height(frame->size[node]) - parts_min(page_edges(engine, node), sdk_height(frame->size[node]));
    uint32_t least = least_height(engine, node);
    uint32_t natural = natural_height(engine, node);
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node] && natural > height; child++) {
        uint32_t own = sdk_height(frame->size[child]);
        if (own > least && scrolls_itself(frame, child)) {
            frame->size[child] = sdk_size(sdk_width(frame->size[child]), own - parts_min(own - least, natural - height));
            natural = natural_height(engine, node);
        }
    }
    return natural;
}

static void hold_inside(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t most = room_height(engine, node);
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        if (scrolls_itself(frame, child)) {
            frame->size[child] = sdk_size(sdk_width(frame->size[child]), parts_min(sdk_height(frame->size[child]), most));
        }
    }
}

static SdkSize whole(JuiEngine *engine, uint32_t node, uint32_t *edges) {
    SdkSize box = engine->frame.size[node];
    *edges = page_edges(engine, node);
    if (sdk_height(box) == 0 || !page_held(engine, node)) {
        return box;
    }
    if (!given_height(engine, node)) {
        return page_own(engine, node, box);
    }
    uint32_t natural = lowered_height(engine, node);
    if (natural <= sdk_height(box) && natural + *edges > sdk_height(box)) {
        uint32_t above = page_edge(engine, node, false);
        *edges = sdk_height(box) - natural > above ? sdk_height(box) - natural : above;
    }
    natural += *edges;
    return natural > sdk_height(box) ? sdk_size(sdk_width(box), natural) : box;
}

static SdkSize full_size(JuiEngine *engine, uint32_t node) {
    uint32_t edges = 0;
    return whole(engine, node, &edges);
}

static void page_scroll(JuiEngine *engine, uint32_t node, SdkSize full, bool moves) {
    JuiFrame *frame = &engine->frame;
    JuiRect rect = {frame->point[node], frame->size[node]};
    frame->size[node] = full;
    if (node != 0) {
        sdk_clip(node, rect.point, rect.size);
    }
    JuiScroll *scroll = jui_frame_scroll_register(engine, node, rect, sdk_axis_vertical);
    if (scroll != 0) {
        scroll->whole = moves ? 1 : 0;
    }
}

static void row_scroll(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    if (page_basic_kind(engine, node) != jui_basic_row || jui_frame_scroll_of(frame, node) != 0) {
        return;
    }
    uint32_t content = jui_frame_reach(frame, node, sdk_axis_horizontal);
    JuiRect rect = {frame->point[node], frame->size[node]};
    if (content <= sdk_width(rect.size)) {
        return;
    }
    frame->size[node] = sdk_size(content, sdk_height(rect.size));
    sdk_clip(node, rect.point, rect.size);
    (void)jui_frame_scroll_register(engine, node, rect, sdk_axis_horizontal);
}

static void default_constraints(JuiFrame *frame, uint32_t node, SdkSize max) {
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        if (jui_frame_overlay_of(frame, child) == jui_overlay_cap) {
            frame->max[child] = max;
            frame->again[child] |= frame->again[node] & (jui_round_again | jui_round_inside);
        }
    }
}

static bool in_round(const JuiFrame *frame, uint32_t node) {
    return (frame->again[node] & (jui_round_again | jui_round_inside)) != 0;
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

static bool part_built(const JuiEngine *engine, uint32_t node) {
    return parts_list_count(engine, node) > engine->frame.count[node];
}

static uint32_t sure_gutter(const JuiEngine *engine, uint32_t node) {
    return (engine->frame.again[node] & jui_round_narrow) != 0 ? jui_scroll_bar_room(engine) : 0;
}

static void start_round(JuiEngine *engine) {
    JuiFrame *frame = &engine->frame;
    memset(frame->again, jui_round_inside, sizeof frame->again);
    memset(frame->flow, 0, sizeof frame->flow);
    if (jui_scroll_bar_room(engine) == 0) {
        return;
    }
    gutters_recall(frame);
    for (uint32_t node = 0; node < frame->nodes; node++) {
        frame->again[node] |= page_list_along(engine, node, false) && part_built(engine, node) ? jui_round_narrow : 0;
    }
}

static SdkSize less_wide(SdkSize size, uint32_t room) {
    return sdk_size(sdk_width(size) - parts_min(room, sdk_width(size)), sdk_height(size));
}

static void constrain_in(JuiEngine *engine, uint32_t node, uint32_t space) {
    JuiFrame *frame = &engine->frame;
    SdkSize own = less_wide(frame->max[node], sure_gutter(engine, node) + space);
    SdkSize max = given_height(engine, node) ? sdk_size(sdk_width(own), sdk_pack_mask) : own;
    default_constraints(frame, node, max);
    frame->current = node;
    if (!hidden_now(frame, node)) {
        parts_constrain(engine, node, max);
        page_free(engine, node, max);
        hide_unbound(engine, node);
    }
}

static void constrain_node(JuiEngine *engine, uint32_t node) {
    uint32_t space = page_space(engine, node);
    constrain_in(engine, node, space);
    uint32_t after = page_space(engine, node);
    if (after != space) {
        constrain_in(engine, node, after);
    }
}

static void constrain_pass(JuiEngine *engine, uint32_t first) {
#ifdef JUI_FRAME_COST
    uint64_t constrain_started = frame_cost_now();
#endif
    for (uint32_t node = first; node < engine->frame.nodes; node++) {
        if (in_round(&engine->frame, node)) {
            engine->frame.flow[node] = node > first ? 0 : engine->frame.flow[node];
            constrain_node(engine, node);
        }
    }
#ifdef JUI_FRAME_COST
    jui_frame_cost_state()->constrain_ns += frame_cost_now() - constrain_started;
#endif
}

static SdkSize clamped(SdkSize size, SdkSize max) {
    return sdk_size(parts_min(sdk_width(size), sdk_width(max)), parts_min(sdk_height(size), sdk_height(max)));
}

static bool wider(JuiEngine *engine, uint32_t node, uint32_t width) {
    bool list = page_list_along(engine, node, true);
    if (!list && page_basic_kind(engine, node) != jui_basic_row) {
        return false;
    }
    return (list && part_built(engine, node)) || sdk_width(parts_measure(engine, node, sdk_size(sdk_pack_mask, sdk_height(engine->frame.max[node])))) > width;
}

static uint32_t bottom_gutter(JuiEngine *engine, uint32_t node, uint32_t width) {
    uint32_t room = jui_scroll_bar_room(engine);
    return room > 0 && wider(engine, node, width) ? room : 0;
}

static void measure_node(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    SdkSize max = frame->max[node];
    if (jui_frame_hidden(frame, node)) {
        frame->size[node] = 0;
        return;
    }
    uint32_t space = page_space(engine, node);
    frame->beside = space;
    SdkSize own = parts_measure(engine, node, less_wide(max, space));
    uint32_t width = sdk_width(own) + sure_gutter(engine, node) + (own != 0 ? space : 0);
    frame->size[node] = clamped(sdk_size(width, sdk_height(own) + bottom_gutter(engine, node, sdk_width(max))), max);
}

static uint32_t label_width(uint32_t kind, uint32_t node) {
    if (kind != jui_basic_text_field && kind != jui_basic_date_time) {
        return 0;
    }
    return sdk_width(sdk_text_size(node, kind == jui_basic_date_time ? jui_basic_date_label : jui_basic_field_label, sdk_style_caption, 0));
}

static bool keeps_width(const JuiEngine *engine, uint32_t kind, uint32_t node) {
    const JuiFrame *frame = &engine->frame;
    if (kind != jui_basic_kind_count) {
        return kind == jui_basic_button;
    }
    return sdk_width(frame->size[node]) < sdk_width(frame->max[node]) && sdk_number(node, sdk_slot_weight) <= 0;
}

static uint32_t least_width(const JuiEngine *engine, uint32_t node) {
    uint32_t kind = page_basic_kind(engine, node);
    uint32_t least = sdk_token(sdk_token_control_height) * jui_weight_floor;
    uint32_t label = label_width(kind, node);
    if (keeps_width(engine, kind, node)) {
        return sdk_pack_mask;
    }
    return (label > least ? label : least) + page_space(engine, node);
}

static void row_shares_in(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    bool fits = jui_frame_row_width(frame, node) <= sdk_width(frame->max[node]);
    bool shares = !fits;
    for (uint32_t child = frame->first[node]; child < frame->first[node] + frame->count[node]; child++) {
        if (!fits || sdk_number(child, sdk_slot_weight) > 0) {
            frame->flow[child] = sdk_size(least_width(engine, child), 0);
            shares = true;
        }
    }
    if (shares) {
        jui_frame_row_shares(frame, node, fits);
    }
}

static void row_shares(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    SdkSize max = frame->max[node];
    frame->max[node] = less_wide(max, page_space(engine, node));
    row_shares_in(engine, node);
    frame->max[node] = max;
}

static void measure_rows_again(JuiEngine *engine, uint32_t first) {
    JuiFrame *frame = &engine->frame;
    for (uint32_t node = first; node < frame->nodes; node++) {
        if ((frame->again[node] & jui_round_again) != 0) {
            constrain_node(engine, node);
        }
        if (in_round(frame, node) && page_basic_kind(engine, node) == jui_basic_row) {
            row_shares(engine, node);
        }
    }
    for (uint32_t node = frame->nodes - 1; node > first; node--) {
        if ((frame->again[node] & jui_round_again) != 0) {
            measure_node(engine, node);
            frame->again[frame->parent[node]] |= jui_round_again;
        }
    }
}

static void measure_pass(JuiEngine *engine, uint32_t first) {
#ifdef JUI_FRAME_COST
    uint64_t measure_started = frame_cost_now();
#endif
    engine->frame.own_box = 0;
    for (uint32_t node = engine->frame.nodes - 1; node > first; node--) {
        if (in_round(&engine->frame, node)) {
            measure_node(engine, node);
        }
    }
    measure_rows_again(engine, first);
#ifdef JUI_FRAME_COST
    jui_frame_cost_state()->measure_ns += frame_cost_now() - measure_started;
#endif
}

static void measure_inside(JuiEngine *engine, uint32_t node, uint32_t width) {
    JuiFrame *frame = &engine->frame;
    for (uint32_t other = 0; other < frame->nodes; other++) {
        frame->again[other] &= jui_round_narrow | jui_round_edge;
    }
    frame->again[node] |= jui_round_inside;
    frame->max[node] = sdk_size(width + sure_gutter(engine, node) + page_space(engine, node), sdk_height(frame->max[node]));
    constrain_pass(engine, node);
    measure_pass(engine, node);
    frame->own_box = 0;
    frame->current = node;
}

static bool longer(JuiEngine *engine, uint32_t node, SdkSize full) {
    SdkSize box = engine->frame.size[node];
    bool list = page_list_along(engine, node, false);
    return full != box || (list && (part_built(engine, node) || natural_height(engine, node) > sdk_height(box)));
}

static uint32_t side_gutter(JuiEngine *engine, uint32_t node, SdkSize full) {
    uint32_t room = jui_scroll_bar_room(engine);
    uint32_t padding = page_basic_kind(engine, node) == jui_basic_card ? sdk_token(sdk_token_card_padding) : 0;
    return room > padding && longer(engine, node, full) ? room - padding : 0;
}

static uint32_t content_height(JuiEngine *engine, uint32_t node) {
    return page_list_along(engine, node, false) ? natural_height(engine, node) : sdk_height(full_size(engine, node));
}

static uint32_t settle_width(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t width = sdk_width(frame->size[node]);
    bool list = page_list_along(engine, node, false) && part_built(engine, node);
    if (sure_gutter(engine, node) > 0 && !list && !gutters_hold(frame, node, content_height(engine, node))) {
        frame->again[node] &= jui_round_edge;
        measure_inside(engine, node, width);
    }
    uint32_t side = side_gutter(engine, node, full_size(engine, node));
    if (side == 0) {
        return 0;
    }
    if (sure_gutter(engine, node) == 0 || width + page_space(engine, node) != sdk_width(frame->max[node])) {
        measure_inside(engine, node, width - parts_min(side, width));
    }
    if (!list) {
        gutters_note(frame, node, parts_min(content_height(engine, node), sdk_height(engine->viewport) * sure_screens));
    }
    return side;
}

static bool cut_off(const JuiEngine *engine, uint32_t node, uint32_t overlay) {
    const JuiFrame *frame = &engine->frame;
    bool low = sdk_top(frame->point[node]) + sdk_height(frame->size[node]) > sdk_height(engine->viewport);
    return low && frame->overlays[overlay].layer == sdk_overlay_modal;
}

static void lift(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t overlay = jui_frame_overlay_of(frame, node);
    if (overlay < jui_overlay_cap && (frame->overlays[overlay].placed == 0 || cut_off(engine, node, overlay))) {
        frame->point[node] = 0;
        frame->size[node] = frame->overlays[overlay].layer == sdk_overlay_toast ? overlays_toast_room(engine, node) : engine->viewport;
    }
}

static void after_paint(JuiEngine *engine, uint32_t node) {
    jui_frame_selection_announce(engine, node);
    list_scroll(engine, node);
    row_scroll(engine, node);
    collection_register(engine, node);
    shortcut_register(engine, node);
    jui_frame_keep_wrong(engine, node);
    jui_frame_hint(engine, node);
    jui_frame_accessibility(engine, node, parts_keeps_name(engine, node));
    jui_frame_accessibility_details(engine, node);
}

static void paint_own(JuiEngine *engine, uint32_t node, SdkSize given) {
    const JuiFrame *frame = &engine->frame;
    if (!parts_paint(engine, node, frame->point[node] + sdk_point(0, page_edge(engine, node, false)), given)) {
        sdk_rect(frame->point[node], frame->size[node], sdk_box_placeholder);
        sdk_a11y(node, sdk_role_group, sdk_slot_count);
        sdk_a11y_state(node, sdk_a11y_busy, sdk_slot_count);
    }
    jui_frame_missing(&engine->frame, node);
}

static void paint_scrolled(JuiEngine *engine, uint32_t node, SdkSize full, SdkSize given) {
    JuiFrame *frame = &engine->frame;
    uint32_t clip = frame->clip[node];
    SdkSize box = frame->size[node];
    bool moves = !given_height(engine, node);
    page_scroll(engine, node, full, moves);
    frame->size[node] = moves ? full : box;
    frame->clip[node] = moves ? frame->inner[node] : clip;
    paint_own(engine, node, given);
    frame->clip[node] = clip;
    hold_inside(engine, node);
    frame->size[node] = full;
}

static void paint_whole(JuiEngine *engine, uint32_t node) {
    SdkSize box = engine->frame.size[node];
    uint32_t side = settle_width(engine, node);
    uint32_t edges = 0;
    SdkSize full = whole(engine, node, &edges);
    uint32_t taken = bottom_gutter(engine, node, sdk_width(box)) + edges;
    SdkSize given = less_wide(sdk_size(sdk_width(full), sdk_height(full) - parts_min(taken, sdk_height(full))), side);
    if (full != box) {
        paint_scrolled(engine, node, full, given);
        return;
    }
    paint_own(engine, node, given);
}

static void paint_node(JuiEngine *engine, uint32_t node) {
    JuiFrame *frame = &engine->frame;
    uint32_t parent = frame->parent[node];
    bool root = parent == jui_row_none || jui_frame_overlay_of(frame, node) < jui_overlay_cap;
    lift(engine, node);
    frame->clip[node] = root ? 0 : frame->inner[parent];
    frame->inner[node] = frame->clip[node];
    frame->current = node;
    if (pane_paint(engine, node) || hidden_now(frame, node)) {
        return;
    }
    uint32_t space = page_space(engine, node);
    frame->point[node] += sdk_point(space / list_across, 0);
    frame->size[node] = less_wide(frame->size[node], space);
    frame->beside = space;
    jui_frame_selection_item(engine, node);
    paint_whole(engine, node);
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

static void paint_overlays(JuiEngine *engine) {
    uint32_t order[jui_overlay_cap];
    uint32_t count = overlays_order(engine, order);
    for (uint32_t i = 0; i < count; i++) {
        overlays_enter(engine, order + i, count - i);
        jui_frame_overlay_panel(engine, order[i]);
        paint_layer(engine, order[i]);
        engine->frame.draw_count -= engine->frame.draws[engine->frame.draw_count - 1].kind == jui_draw_way ? 1 : 0;
    }
    jui_told_line(engine);
}

void passes_run(JuiEngine *engine) {
    engine->builds++;
    JuiFrame *frame = &engine->frame;
    notice_open(engine);
    if (frame->nodes == 0) {
        notice_draw(engine);
        return;
    }
    frame->max[0] = engine->viewport;
    start_round(engine);
    constrain_pass(engine, 0);
    measure_pass(engine, 0);
    frame->point[0] = 0;
    frame->size[0] = engine->viewport;
    overlays_open(engine);
    paint_layer(engine, jui_overlay_cap);
    paint_overlays(engine);
    notice_draw(engine);
    jui_frame_name_stops(engine);
}
