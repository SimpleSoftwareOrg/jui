#include "core/draw/cpu.h"
#include "render/raster/raster.h"
#include "runner.h"

enum {
    contrast_pixel_cap = 4194304
};

static uint8_t texels[(size_t)jui_draw_cpu_atlas_side * jui_draw_cpu_atlas_side * text_atlas_texel_bytes];
static uint8_t pixels[(size_t)contrast_pixel_cap * raster_pixel_bytes];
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

uint32_t runner_contrast(Invariants *checks, JuiEngine *engine) {
    if (invariants_contrast_plan(checks, engine) == 0) {
        return checks->found_count;
    }
    struct render_surface surface = jui_draw_surface(engine, jui_draw_cpu_atlas_side);
    bool fits = surface.width <= raster_width_limit && (uint64_t)surface.width * surface.height <= contrast_pixel_cap;
    if (surface.width == 0 || surface.height == 0 || !fits || !runner_fonts()) {
        return checks->found_count;
    }
    uint32_t scale = engine->scale > 0 ? engine->scale : jui_scale_unit;
    uint32_t first = checks->looks.top;
    uint32_t last = checks->looks.bottom < surface.height ? checks->looks.bottom : surface.height;
    if (first >= last) {
        return checks->found_count;
    }
    struct raster_rows rows = {pixels + (size_t)first * surface.width * raster_pixel_bytes, surface.width, first, last - first};
    if (!jui_draw_settle(&drawing, engine, instances, jui_draw_cpu_instance_cap) || !raster_of(engine, &rows)) {
        return checks->found_count;
    }
    InvariantRaster raster = {pixels, surface.width, surface.height, raster_pixel_bytes, scale};
    return invariants_contrast(checks, engine, &raster);
}
