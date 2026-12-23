#include "core/draw/cpu.h"

static uint8_t texels[jui_draw_cpu_atlas_side * jui_draw_cpu_atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct render_instance instances[jui_draw_cpu_instance_cap];
static const struct render_picture *pictures;
static uint32_t picture_count;

bool jui_draw_cpu_open(JuiDrawing *drawing) {
    bool reset = text_atlas_reset(&atlas, texels, jui_draw_cpu_atlas_side);
    jui_draw_open(drawing, &atlas);
    return reset;
}

bool jui_draw_cpu_settle(JuiDrawing *drawing, const JuiEngine *engine) {
    return jui_draw_settle(drawing, engine, instances, jui_draw_cpu_instance_cap);
}

void jui_draw_cpu_pictures(const struct render_picture *shown, uint32_t count) {
    pictures = shown;
    picture_count = count;
}

static const struct render_picture *picture_at(const struct render_list *list, uint32_t index) {
    const float *params = list->items[index].params;
    for (uint32_t i = 0; i < picture_count && params[render_param_kind] == (float)render_kind_image; i++) {
        if ((float)pictures[i].number == params[render_param_picture]) {
            return &pictures[i];
        }
    }
    return NULL;
}

static uint32_t run_from(const struct render_list *list, uint32_t first) {
    uint32_t end = first;
    while (end < list->count && picture_at(list, end) == NULL) {
        end++;
    }
    return end > first ? end - first : 1;
}

static void raster_parts(const struct render_list *list, struct raster_rows *rows) {
    struct render_list part = *list;
    for (uint32_t first = 0; first < list->count; first += part.count) {
        part.items = list->items + first;
        part.count = run_from(list, first);
        const struct render_picture *picture = picture_at(list, first);
        struct render_atlas page = picture != NULL ? picture->page : text_atlas_view(&atlas);
        raster_over(&part, &page, rows);
    }
}

static void raster_clear(const struct render_list *list, struct raster_rows *rows) {
    struct render_list empty = *list;
    empty.count = 0;
    raster_rows(&empty, NULL, rows);
}

bool jui_draw_cpu_raster(JuiDrawing *drawing, const JuiEngine *engine, struct raster_rows *rows) {
    bool drawn = drawing->list.first == 0 || jui_draw_batch(drawing, engine, 0);
    raster_clear(&drawing->list, rows);
    raster_parts(&drawing->list, rows);
    uint32_t batches = jui_draw_batches(drawing);
    for (uint32_t batch = 1; batch < batches && drawn; batch++) {
        drawn = jui_draw_batch(drawing, engine, batch);
        raster_parts(&drawing->list, rows);
    }
    return drawn;
}

struct render_atlas jui_draw_cpu_view(void) {
    return text_atlas_view(&atlas);
}
