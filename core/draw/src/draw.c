#include "core/draw/draw.h"

void jui_draw_open(JuiDrawing *drawing, struct text_atlas *atlas) {
    drawing->atlas = atlas;
    drawing->missing = 0;
    jui_fonts_reset(atlas);
    draw_images_open(drawing);
}

static uint32_t scale_of(const JuiEngine *engine) {
    return engine->scale > 0 ? engine->scale : jui_scale_unit;
}

static uint32_t device(uint32_t pixels, uint32_t scale) {
    return pixels / jui_scale_unit * scale + pixels % jui_scale_unit * scale / jui_scale_unit;
}

struct render_surface jui_draw_surface(const JuiEngine *engine, int32_t atlas_side) {
    uint32_t scale = scale_of(engine);
    uint32_t side = atlas_side > 0 ? (uint32_t)atlas_side : 1;
    struct render_surface surface = {device(sdk_width(engine->viewport), scale), device(sdk_height(engine->viewport), scale), side, side};
    return surface;
}

static int32_t paint_scale(const JuiEngine *engine) {
    uint32_t scaled = device(paint_scale_unit, scale_of(engine));
    return scaled < paint_scale_limit ? (int32_t)scaled : paint_scale_limit;
}

static void background(JuiDrawing *drawing, const struct render_surface *surface, int32_t scale) {
    struct render_area whole = {0, 0, (int32_t)(surface->width * render_subpixels), (int32_t)(surface->height * render_subpixels)};
    struct render_box_style style = paint_box_style(sdk_box_surface, scale);
    bool drawn = render_list_box(&drawing->list, &whole, &style);
    drawing->missing += drawn ? 0 : 1;
}

static uint32_t bar_variants(const JuiEngine *engine, const JuiScroll *scroll) {
    const JuiDrag *drag = &engine->drag;
    uint32_t row = engine->frame.row[scroll->node];
    bool grabbed = drag->thumb && drag->row == row;
    bool held = grabbed || (drag->dragging && drag->row == row);
    bool hovered = grabbed || drag->bar_row == row;
    return (held ? sdk_variant_pressed : 0) | (hovered ? sdk_variant_hover : 0);
}

static bool under_modal(const JuiFrame *frame, uint32_t node) {
    bool modal = false;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *overlay = &frame->overlays[i];
        if (overlay->layer == sdk_overlay_modal && overlay->children == 0 && !jui_frame_hidden(frame, overlay->node)) {
            modal = true;
            if (jui_frame_within(frame, node, overlay->node)) {
                return false;
            }
        }
    }
    return modal;
}

static void scrollbars(struct paint_target *target, const JuiEngine *engine) {
    for (uint32_t i = 0; i < engine->frame.scroll_count; i++) {
        const JuiScroll *scroll = &engine->frame.scrolls[i];
        if (under_modal(&engine->frame, scroll->node)) {
            continue;
        }
        struct paint_scroll bar = {scroll->rect, scroll->content, scroll->offset, scroll->axis, bar_variants(engine, scroll),
                                   jui_scroll_bar_shown(engine, scroll), jui_frame_content_shift(&engine->frame, scroll->node)};
        bool drawn = paint_scrollbar(target, &bar);
        (void)drawn;
    }
}

static bool paint_window(JuiDrawing *drawing, const JuiEngine *engine, uint32_t first) {
    struct render_surface surface = jui_draw_surface(engine, drawing->atlas != NULL ? drawing->atlas->side : 1);
    render_list_reset(&drawing->list, drawing->storage, drawing->capacity, &surface);
    render_list_window(&drawing->list, first);
    int32_t scale = paint_scale(engine);
    drawing->missing = 0;
    background(drawing, &surface, scale);
    struct paint_images pictures = draw_images_resolve(drawing, engine, scale);
    struct paint_target target = {{&drawing->list, drawing->atlas}, jui_fonts_current(), scale, pictures};
    drawing->missing += paint_frame(&target, &engine->frame);
    scrollbars(&target, engine);
    return drawing->list.refused == render_list_after(&drawing->list);
}

bool jui_draw_frame(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage, uint32_t capacity) {
    drawing->storage = storage;
    drawing->capacity = capacity;
    bool sound = paint_window(drawing, engine, 0);
    drawing->total = drawing->list.total;
    return sound && jui_draw_batches(drawing) * (uint64_t)capacity >= drawing->total;
}

uint32_t jui_draw_batches(const JuiDrawing *drawing) {
    if (drawing->capacity == 0) {
        return 0;
    }
    uint32_t batches = drawing->total / drawing->capacity + (drawing->total % drawing->capacity != 0 ? 1 : 0);
    return batches < jui_draw_batch_limit ? batches : jui_draw_batch_limit;
}

bool jui_draw_batch(JuiDrawing *drawing, const JuiEngine *engine, uint32_t batch) {
    if (batch >= jui_draw_batches(drawing)) {
        return false;
    }
    bool sound = paint_window(drawing, engine, batch * drawing->capacity);
    return sound && drawing->list.total == drawing->total;
}

bool jui_draw_settle(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage, uint32_t capacity) {
    bool drawn = jui_draw_frame(drawing, engine, storage, capacity);
    for (uint32_t round = 0; round < jui_draw_glyph_rounds && drawn && drawing->missing != 0 && drawing->atlas != NULL; round++) {
        text_atlas_step(drawing->atlas, jui_draw_glyphs_per_round);
        text_atlas_next_frame(drawing->atlas);
        drawn = jui_draw_frame(drawing, engine, storage, capacity);
    }
    return drawn && drawing->missing == 0;
}
