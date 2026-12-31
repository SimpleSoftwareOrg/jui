#include "core/draw/cpu.h"
#include "runner.h"

enum { sides = 2 };

static const float half = 0.5f;

typedef struct {
    float start;
    float end;
} Reach;

static struct render_instance spare;
static struct render_list counted;

uint32_t runner_bars_start(const JuiEngine *engine, const JuiDrawing *drawing) {
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    render_list_reset(&counted, &spare, 0, &surface);
    struct paint_images pictures = {drawing->pictures, drawing->picture_count};
    uint32_t scale = engine->scale > 0 ? engine->scale : jui_scale_unit;
    struct paint_target target = {{.list = &counted, .atlas = drawing->atlas}, jui_fonts_current(), (int32_t)(paint_scale_unit * scale / jui_scale_unit), pictures, 0, 0, 0, false};
    uint32_t missing = paint_frame(&target, &engine->frame);
    (void)missing;
    return counted.total;
}

static Reach reach_of(const float *area, uint32_t axis) {
    Reach reach = {area[axis], area[axis] + area[axis + sides]};
    return reach;
}

static Reach clip_of(const float *clip, uint32_t axis) {
    Reach reach = {clip[axis], clip[axis + sides]};
    return reach;
}

static Reach common(Reach one, Reach two) {
    Reach both = {one.start > two.start ? one.start : two.start, one.end < two.end ? one.end : two.end};
    return both;
}

static uint32_t pixels(const JuiEngine *engine, float value) {
    float scale = engine->scale > 0 ? (float)engine->scale / (float)jui_scale_unit : 1;
    return value > 0 ? (uint32_t)(value / scale + half) : 0;
}

static JuiRect rect_of(const JuiEngine *engine, Reach across, Reach down) {
    uint32_t left = pixels(engine, across.start);
    uint32_t top = pixels(engine, down.start);
    return (JuiRect){sdk_point(left, top), sdk_size(pixels(engine, across.end) - left, pixels(engine, down.end) - top)};
}

static void judge(Invariants *checks, JuiEngine *engine, const struct render_instance *bar) {
    Reach across = reach_of(bar->rect, 0);
    Reach down = reach_of(bar->rect, 1);
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    Reach seen_across = common(common(across, clip_of(bar->clip, 0)), (Reach){0, (float)surface.width});
    Reach seen_down = common(common(down, clip_of(bar->clip, 1)), (Reach){0, (float)surface.height});
    if (seen_across.end > seen_across.start && seen_down.end > seen_down.start) {
        (void)invariants_bar(checks, engine, rect_of(engine, across, down), rect_of(engine, seen_across, seen_down));
    }
}

void runner_bars(Invariants *checks, JuiEngine *engine, const struct render_list *list, uint32_t start) {
    for (uint32_t i = start > list->first ? start - list->first : 0; i < list->count; i++) {
        judge(checks, engine, &list->items[i]);
    }
}
