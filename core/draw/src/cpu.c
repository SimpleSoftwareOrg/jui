#include "core/draw/cpu.h"

static uint8_t texels[jui_draw_cpu_atlas_side * jui_draw_cpu_atlas_side * text_atlas_texel_bytes];
static struct text_atlas atlas;
static struct render_instance instances[jui_draw_cpu_instance_cap];

bool jui_draw_cpu_open(JuiDrawing *drawing) {
    bool reset = text_atlas_reset(&atlas, texels, jui_draw_cpu_atlas_side);
    jui_draw_open(drawing, &atlas);
    return reset;
}

bool jui_draw_cpu_settle(JuiDrawing *drawing, const JuiEngine *engine) {
    return jui_draw_settle(drawing, engine, instances, jui_draw_cpu_instance_cap);
}

struct render_atlas jui_draw_cpu_view(void) {
    return text_atlas_view(&atlas);
}
