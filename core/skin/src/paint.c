#include "skin.h"

enum {
    halves = 2,
    quarters = 4
};

static bool inverse[jui_frame_node_cap];

static bool on_primary(const JuiEngine *engine, uint32_t node) {
    for (uint32_t level = 0; level < jui_frame_level_cap && node < engine->frame.nodes; level++) {
        if (inverse[node]) {
            return true;
        }
        node = engine->frame.parent[node];
    }
    return false;
}

static struct render_box_style box_style(uint32_t box, uint32_t variants) {
    BoxTokens tokens = skin_box_tokens(box, variants);
    int32_t radius = skin_metric(tokens.radius);
    struct render_box_style style = {{radius, radius, radius, radius}, skin_metric(tokens.width), skin_colour(tokens.fill), skin_colour(tokens.border)};
    return style;
}

static bool paint_rect(const JuiDraw *draw, struct render_list *list) {
    uint32_t box = draw->style & ((1u << sdk_variant_shift) - 1);
    if (draw->node < jui_frame_node_cap) {
        inverse[draw->node] = inverse[draw->node] || box == sdk_box_button_primary;
    }
    struct render_box_style style = box_style(box, draw->style >> sdk_variant_shift);
    struct render_area area = skin_area(draw->point, draw->size);
    return render_list_box(list, &area, &style);
}

static bool paint_icon(const JuiDraw *draw, struct render_list *list) {
    struct render_area area = skin_area(draw->point, draw->size);
    int32_t inset = area.width / quarters;
    area.left += inset;
    area.top += inset;
    area.width -= inset * halves;
    area.height -= inset * halves;
    int32_t radius = area.width / halves;
    struct render_colour colour = skin_colour(skin_text_colour(draw->style & sdk_pack_mask));
    struct render_box_style style = {{radius, radius, radius, radius}, 0, colour, colour};
    return render_list_box(list, &area, &style);
}

static void clip_to(const JuiEngine *engine, const JuiDraw *draw, struct render_list *list) {
    if (draw->clip == 0 || draw->clip > engine->frame.clip_count) {
        render_list_clip(list, 0);
        return;
    }
    const JuiRect *rect = &engine->frame.clips[draw->clip - 1];
    struct render_area area = skin_area(rect->point, rect->size);
    render_list_clip(list, &area);
}

static bool paint_draw(const JuiEngine *engine, const JuiDraw *draw, struct render_list *list) {
    clip_to(engine, draw, list);
    switch (draw->kind) {
    case jui_draw_rect: return paint_rect(draw, list);
    case jui_draw_text: return skin_text(engine, draw, list, on_primary(engine, draw->node));
    case jui_draw_icon: return paint_icon(draw, list);
    default: return true;
    }
}

bool jui_skin_paint(const JuiEngine *engine, struct render_list *list) {
    struct render_box_style page = {{0, 0, 0, 0}, 0, skin_colour(sdk_token_color_background), skin_colour(sdk_token_color_background)};
    struct render_area whole = {0, 0, skin_device(list->surface.width), skin_device(list->surface.height)};
    for (uint32_t i = 0; i < jui_frame_node_cap; i++) {
        inverse[i] = false;
    }
    skin_set_scale(engine->scale);
    render_list_clip(list, 0);
    bool done = render_list_box(list, &whole, &page);
    for (uint32_t i = 0; i < engine->frame.draw_count && done; i++) {
        done = paint_draw(engine, &engine->frame.draws[i], list);
    }
    return done && list->refused == 0;
}
