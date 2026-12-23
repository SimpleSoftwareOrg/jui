#include "core/draw/cpu.h"
#include "render/raster/raster.h"
#include "runner.h"

static uint8_t texels[(size_t)jui_draw_cpu_atlas_side * jui_draw_cpu_atlas_side * text_atlas_texel_bytes];
static uint8_t pixels[(size_t)band_pixels * raster_pixel_bytes];
static struct text_atlas atlas;
static struct render_instance instances[jui_draw_cpu_instance_cap];
static JuiDrawing drawing;

bool runner_contrast_open(void) {
    bool reset = text_atlas_reset(&atlas, texels, jui_draw_cpu_atlas_side);
    jui_draw_open(&drawing, &atlas);
    return reset;
}

static bool raster_of(const JuiEngine *engine, struct raster_rows *rows) {
    struct render_atlas view = text_atlas_view(&atlas);
    bool drawn = drawing.list.first == 0 || jui_draw_batch(&drawing, engine, 0);
    raster_rows(&drawing.list, &view, rows);
    uint32_t batches = jui_draw_batches(&drawing);
    for (uint32_t batch = 1; batch < batches && drawn; batch++) {
        drawn = jui_draw_batch(&drawing, engine, batch);
        raster_over(&drawing.list, &view, rows);
    }
    return drawn;
}

static bool judge_band(Invariants *checks, JuiEngine *engine, const struct render_surface *surface) {
    uint32_t planned = checks->looks.planned;
    uint32_t first = checks->looks.top;
    uint32_t left = surface->height - first;
    uint32_t most = runner_band_rows("JUI_CONTRAST_ROWS", surface->width);
    uint32_t wanted = checks->looks.bottom - first;
    uint32_t count = wanted < left ? wanted : left;
    struct raster_rows rows = {pixels, surface->width, first, count < most ? count : most};
    if (!raster_of(engine, &rows)) {
        return false;
    }
    uint32_t scale = engine->scale > 0 ? engine->scale : jui_scale_unit;
    InvariantRaster raster = {pixels, surface->width, surface->height, raster_pixel_bytes, scale, rows.first, rows.count};
    (void)invariants_contrast(checks, engine, &raster);
    return checks->looks.planned < planned;
}

uint32_t runner_contrast(Invariants *checks, JuiEngine *engine) {
    if (invariants_contrast_plan(checks, engine) == 0) {
        return checks->found_count;
    }
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    if (surface.width == 0 || surface.height == 0) {
        return checks->found_count;
    }
    bool drawn = surface.width <= raster_width_limit && runner_fonts() && jui_draw_settle(&drawing, engine, instances, jui_draw_cpu_instance_cap);
    while (drawn && checks->looks.planned > 0 && checks->looks.top < surface.height) {
        drawn = judge_band(checks, engine, &surface);
    }
    return drawn ? checks->found_count : invariants_contrast_missed(checks, engine);
}
