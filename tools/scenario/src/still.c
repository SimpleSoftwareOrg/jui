#include <string.h>

#include "core/draw/cpu.h"
#include "runner.h"

static uint8_t texels[(size_t)jui_draw_cpu_atlas_side * jui_draw_cpu_atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct render_instance instances[jui_draw_cpu_instance_cap];
static JuiDrawing drawing;

bool runner_still_open(void) {
    bool reset = text_atlas_reset(&atlas, texels, jui_draw_cpu_atlas_side);
    jui_draw_open(&drawing, &atlas);
    return reset;
}

const JuiDrawing *runner_still_drawing(void) {
    return &drawing;
}

static uint64_t part_of(uint64_t hash, const struct render_list *list) {
    for (uint32_t i = 0; i < list->count; i++) {
        const struct render_instance *item = &list->items[i];
        struct render_instance placed = {0};
        bool textured = item->params[0] == (float)render_kind_glyph || item->params[0] == (float)render_kind_image;
        placed.params[0] = item->params[0];
        if (!textured) {
            memcpy(placed.params, item->params, sizeof placed.params);
            memcpy(placed.extra, item->extra, sizeof placed.extra);
        }
        memcpy(placed.rect, item->rect, sizeof placed.rect);
        memcpy(placed.radii, item->radii, sizeof placed.radii);
        memcpy(placed.clip, item->clip, sizeof placed.clip);
        memcpy(placed.fill, item->fill, sizeof placed.fill);
        memcpy(placed.edge, item->edge, sizeof placed.edge);
        hash = render_digest(hash, (const uint8_t *)&placed, sizeof placed);
    }
    return hash;
}

static bool picture_of(Invariants *checks, JuiEngine *engine, uint64_t *picture) {
    bool drawn = jui_draw_settle(&drawing, engine, instances, jui_draw_cpu_instance_cap);
    jui_engine_signs_unknown(engine, drawing.unknown.owner, drawing.unknown.signs, drawing.unknown.count);
    uint32_t bars = runner_bars_start(engine, &drawing);
    *picture = part_of(drawing.total, &drawing.list);
    runner_bars(checks, engine, &drawing.list, bars);
    for (uint32_t batch = 1; batch < jui_draw_batches(&drawing) && drawn; batch++) {
        drawn = jui_draw_batch(&drawing, engine, batch);
        *picture = part_of(*picture, &drawing.list);
        runner_bars(checks, engine, &drawing.list, bars);
    }
    return drawn;
}

uint32_t runner_still(Invariants *checks, JuiEngine *engine) {
    uint64_t picture = 0;
    if ((checks->options & invariant_sparse) != 0 || !runner_fonts() || !picture_of(checks, engine, &picture)) {
        return checks->found_count;
    }
    return invariants_picture(checks, engine, jui_draw_digest(engine), picture);
}
