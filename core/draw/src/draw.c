#include "core/draw/draw.h"

#include "core/frame/refuse.h"

#include <stddef.h>

#include "core/host/host.h"

typedef struct {
    uint32_t node;
    uint32_t axis;
    int32_t sub;
    bool whole;
} Fine;

typedef struct {
    uint32_t viewport;
    uint32_t scale;
    uint32_t fine_node;
    int32_t fine_sub;
    uint32_t tokens[sdk_token_count];
    struct paint_scroll bars[jui_scroll_cap];
} Look;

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
    SdkSize window = jui_frame_window(engine);
    struct render_surface surface = {device(sdk_width(window), scale), device(sdk_height(window), scale), side, side};
    return surface;
}

static int32_t paint_scale(const JuiEngine *engine) {
    uint32_t scaled = device(paint_scale_unit, scale_of(engine));
    return scaled < paint_scale_limit ? (int32_t)scaled : paint_scale_limit;
}


static uint32_t bar_variants(const JuiEngine *engine, const JuiScroll *scroll) {
    const JuiDrag *drag = &engine->drag;
    bool across = scroll->axis == sdk_axis_horizontal;
    bool chosen = drag->bar_across == across;
    bool hovered = chosen && jui_frame_stands(&engine->frame, scroll->node, drag->bar);
    bool held = hovered && drag->thumb;
    bool same = drag->bar_was_across == across && jui_frame_stands(&engine->frame, scroll->node, drag->bar_was);
    uint32_t wide = same ? drag->bar_wide_share : 0;
    uint32_t touch = jui_scroll_bar_room(engine) == 0 ? paint_bar_touch : 0;
    return (held ? sdk_variant_pressed : 0) | (hovered ? sdk_variant_hover : 0) | touch | wide << paint_bar_wide_shift;
}

static bool under_modal(const JuiFrame *frame, uint32_t node) {
    bool modal = false;
    for (uint32_t i = 0; i < frame->overlay_count; i++) {
        const JuiOverlay *overlay = &frame->overlays[i];
        if (overlay->layer == sdk_overlay_modal && !jui_frame_hidden(frame, overlay->node)) {
            modal = true;
            if (jui_frame_within(frame, node, overlay->node)) {
                return false;
            }
        }
    }
    return modal;
}

static uint32_t painted_level(uint32_t shown) {
    uint32_t alpha = shown * paint_bar_alpha / jui_scroll_bar_opaque;
    return (alpha * jui_scroll_bar_opaque + paint_bar_alpha - 1) / paint_bar_alpha;
}

__attribute__((noinline, minsize)) static Fine fine_of(const JuiEngine *engine) {
    Fine fine = {0, 0, 0, false};
    if (scale_of(engine) <= jui_scale_unit || engine->scroll_dev == 0) {
        return fine;
    }
    for (uint32_t i = 0; i < engine->frame.scroll_count; i++) {
        const JuiScroll *scroll = &engine->frame.scrolls[i];
        if (scroll->row == 0 && scroll->offset == engine->scroll_fine_offset && jui_frame_stands(&engine->frame, scroll->node, engine->drag.place)) {
            fine = (Fine){scroll->node, scroll->axis, engine->scroll_dev * render_subpixels, scroll->whole != 0};
            return fine;
        }
    }
    return fine;
}

static struct paint_scroll bar_of(const JuiEngine *engine, const JuiScroll *scroll, const Fine *fine) {
    uint32_t shown = under_modal(&engine->frame, scroll->node) ? 0 : jui_scroll_bar_shown(engine, scroll, engine->clock);
    int32_t own = fine->sub != 0 && scroll->node == fine->node && scroll->axis == fine->axis ? fine->sub : 0;
    struct paint_scroll bar = {scroll->rect, scroll->content, scroll->offset, scroll->axis, bar_variants(engine, scroll),
                               painted_level(shown), jui_frame_outer_shift(&engine->frame, scroll->node), own};
    return bar;
}

static void scrollbars(struct paint_target *target, const JuiEngine *engine, const Fine *fine) {
    for (uint32_t i = 0; i < jui_frame_bars(&engine->frame); i++) {
        const JuiScroll *scroll = jui_frame_bar(&engine->frame, i);
        struct paint_scroll bar = bar_of(engine, scroll, fine);
        paint_clip_around(target, &engine->frame, scroll->node);
        bool drawn = paint_scrollbar(target, &bar);
        (void)drawn;
    }
    render_list_clip(target->canvas.list, NULL);
}

static void read_look(Look *look, const JuiEngine *engine) {
    Fine fine = fine_of(engine);
    look->viewport = jui_frame_window(engine);
    look->scale = scale_of(engine);
    look->fine_node = fine.node;
    look->fine_sub = fine.sub;
    for (uint32_t token = 0; token < sdk_token_count; token++) {
        look->tokens[token] = jui_host_token(token);
    }
    for (uint32_t i = 0; i < jui_frame_bars(&engine->frame); i++) {
        look->bars[i] = bar_of(engine, jui_frame_bar(&engine->frame, i), &fine);
    }
}

static uint64_t mix(uint64_t hash, const void *items, size_t bytes) {
    return render_digest(hash, items, bytes);
}

uint64_t jui_draw_digest(const JuiEngine *engine) {
    static Look look;
    read_look(&look, engine);
    const JuiFrame *frame = &engine->frame;
    uint64_t hash = mix(frame->digest, &look, offsetof(Look, bars) + jui_frame_bars(frame) * sizeof look.bars[0]);
    hash = mix(hash, frame->clips, frame->clip_count * sizeof frame->clips[0]);
    hash = mix(hash, frame->scrolls, frame->scroll_count * sizeof frame->scrolls[0]);
    hash = mix(hash, frame->parent, frame->nodes * sizeof frame->parent[0]);
    hash = mix(hash, frame->inner, frame->nodes * sizeof frame->inner[0]);
    return mix(hash, frame->clip, frame->nodes * sizeof frame->clip[0]);
}

static bool whole(const struct render_list *list) {
    return list->refused == render_list_after(list);
}

static struct paint_target target_of(JuiDrawing *drawing, int32_t scale, const Fine *fine) {
    struct paint_images pictures = {drawing->pictures, drawing->picture_count};
    struct paint_target target = {{&drawing->list, drawing->atlas, &drawing->unknown, 0}, jui_fonts_current(), scale, pictures,
                                  fine->node, fine->axis == sdk_axis_horizontal ? fine->sub : 0, fine->axis == sdk_axis_vertical ? fine->sub : 0, fine->whole};
    return target;
}

static uint32_t paint_window(JuiDrawing *drawing, const JuiEngine *engine, uint32_t first) {
    struct render_surface surface = jui_draw_surface(engine, drawing->atlas != NULL ? drawing->atlas->side : 1);
    surface.atlas_height = drawing->atlas != NULL ? (uint32_t)text_atlas_height(drawing->atlas) : surface.atlas_height;
    struct render_place from = drawing->list.next;
    render_list_reset(&drawing->list, drawing->storage, drawing->capacity, &surface);
    render_list_window(&drawing->list, first);
    drawing->list.next = from;
    drawing->list.total = from.before;
    int32_t scale = paint_scale(engine);
    drawing->list.clear = paint_box_style(sdk_box_surface, scale).fill;
    Fine fine = fine_of(engine);
    struct paint_target target = target_of(drawing, scale, &fine);
    uint32_t missing = paint_frame(&target, &engine->frame);
    if (!render_list_filled(&drawing->list)) {
        scrollbars(&target, engine, &fine);
    }
    return missing;
}

static void start_over(JuiDrawing *drawing, const JuiEngine *engine) {
    draw_images_resolve(drawing, engine, paint_scale(engine));
    drawing->list.next = (struct render_place){0, 0, 0, 0};
    drawing->painted = engine->frame.digest;
}

bool jui_draw_frame(JuiDrawing *drawing, const JuiEngine *engine, struct render_instance *storage, uint32_t capacity) {
    drawing->storage = storage;
    drawing->capacity = capacity;
    drawing->unknown.count = 0;
    start_over(drawing, engine);
    drawing->missing = paint_window(drawing, engine, 0);
    drawing->total = drawing->list.total;
    return whole(&drawing->list) && jui_draw_batches(drawing) * (uint64_t)capacity >= drawing->total;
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
    uint32_t first = batch * drawing->capacity;
    if (first != drawing->list.first + drawing->capacity || engine->frame.digest != drawing->painted) {
        start_over(drawing, engine);
    }
    uint32_t missing = paint_window(drawing, engine, first);
    (void)missing;
    return whole(&drawing->list) && (render_list_filled(&drawing->list) || drawing->list.total == drawing->total);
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
