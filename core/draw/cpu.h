#ifndef JUI_CORE_DRAW_CPU_H
#define JUI_CORE_DRAW_CPU_H

#include <stdbool.h>

#include "core/draw/draw.h"
#include "render/raster/raster.h"

enum {
    jui_draw_cpu_atlas_side = 512,
    jui_draw_cpu_instance_cap = 256
};

bool jui_draw_cpu_open(JuiDrawing *drawing);
bool jui_draw_cpu_settle(JuiDrawing *drawing, const JuiEngine *engine);
bool jui_draw_cpu_raster(JuiDrawing *drawing, const JuiEngine *engine, struct raster_rows *rows);
bool jui_draw_cpu_image(JuiDrawing *drawing, const JuiImageRequest *request, const uint8_t *pixels);
struct render_atlas jui_draw_cpu_view(void);

#endif
